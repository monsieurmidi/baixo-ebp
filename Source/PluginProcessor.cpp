#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cctype>
#include <cmath>
#include <random>
#include <algorithm>
#include <cstdlib>
#include <climits>
#include <cstdio>
#include <complex>

static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;
    params.push_back(std::make_unique<AudioParameterFloat>(
        ParameterID { "volume", 1 }, "Volume", NormalisableRange<float>(-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel("dB")));
    params.push_back(std::make_unique<AudioParameterFloat>(
        ParameterID { "tone", 1 }, "Tone", NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.8f,
        AudioParameterFloatAttributes().withLabel("dB")));
    params.push_back(std::make_unique<AudioParameterFloat>(
        ParameterID { "release", 1 }, "Release", NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f,
        AudioParameterFloatAttributes().withLabel("dB")));
    params.push_back(std::make_unique<AudioParameterFloat>(
        ParameterID { "drive", 1 }, "Drive", NormalisableRange<float>(0.0f, 24.0f, 0.1f), 3.0f,
        AudioParameterFloatAttributes().withLabel("dB")));
    params.push_back(std::make_unique<AudioParameterFloat>(
        ParameterID { "preamp", 1 }, "Preamp", NormalisableRange<float>(-36.0f, 12.0f, 0.1f), -18.0f,
        AudioParameterFloatAttributes().withLabel("dB")));
    {
        auto models = BaixoEBPAudioProcessor::ampModels();
        juce::StringArray labels;
        int def = 1;
        for (int i = 0; i < (int) models.size(); ++i)
        {
            labels.add(models[(size_t) i].label);
            if (models[(size_t) i].label.containsIgnoreCase("EBP Bassman Round")) def = i;
            else if (def == 1 && models[(size_t) i].label.containsIgnoreCase("Bassman")) def = i;
        }
        if (labels.isEmpty()) { labels.add("Off (DI)"); def = 0; }
        params.push_back(std::make_unique<AudioParameterChoice>(
            ParameterID { "ampmodel", 1 }, "Amp", labels, def));
    }
    return { params.begin(), params.end() };
}

// ---------- parsing de nome de arquivo Growlybass: "eb3_f_rr1.wav", "a2_staccato_rr1.wav" ----------
static bool parseNoteToken(const juce::String& token, int& midiOut)
{
    if (token.length() < 2) return false;
    static const int base[] = { 0, 2, 4, 5, 7, 9, 11 };
    char c = token[0];
    int idx = -1;
    for (int i = 0; i < 7; ++i) { const char* n = "cdefgab"; if (c == n[i]) idx = i; }
    if (idx < 0) return false;
    int semi = base[idx];
    int pos = 1;
    if (pos < (int) token.length() && (token[pos] == 'b' || token[pos] == '#'))
    {
        semi += (token[pos] == 'b') ? -1 : 1;
        ++pos;
    }
    if (pos >= (int) token.length()) return false;
    bool neg = false;
    if (token[pos] == '-') { neg = true; ++pos; }
    int oct = 0; bool any = false;
    while (pos < (int) token.length() && std::isdigit((unsigned char) token[pos]))
    {
        oct = oct * 10 + (token[pos] - '0'); any = true; ++pos;
    }
    if (!any) return false;
    if (neg) oct = -oct;
    midiOut = (oct + 1) * 12 + semi;
    return midiOut >= 0 && midiOut <= 127;
}


// ------------------------------------------------------------------ amp/cab (convolucao estilo REAPER)
std::vector<BaixoEBPAudioProcessor::AmpModelInfo> BaixoEBPAudioProcessor::ampModels()
{
    std::vector<AmpModelInfo> out;
    out.push_back({ "Off (DI direto)", {}, 0, {} });

    auto brandOf = [](const juce::String& fileNameNoExt)
    {
        auto amp = fileNameNoExt.upToFirstOccurrenceOf(" - ", false, false);
        return amp.startsWithIgnoreCase("Mesa Boogie") ? juce::String("Mesa Boogie")
                                                       : amp.upToFirstOccurrenceOf(" ", false, false);
    };

    // hierarquia: BaixoEBP/AmpModels/<Classe>/*.wav (copia organizada dos IRs do REAPER)
    auto homeDir = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    juce::File organized;
    {
        std::vector<juce::File> candidates;
        candidates.push_back(juce::File(std::getenv("BAIXOEBP_AMPS") != nullptr ? juce::String(std::getenv("BAIXOEBP_AMPS")) : juce::String()));
        candidates.push_back(homeDir.getChildFile(".local/share/BaixoEBP/AmpModels"));
        candidates.push_back(juce::File("/usr/local/share/BaixoEBP/AmpModels"));
        candidates.push_back(juce::File("/opt/BaixoEBP/AmpModels"));
        for (auto& c : candidates)
        {
            if (!c.isDirectory()) continue;
            auto anyWav = c.findChildFiles(juce::File::findFiles, true, "*.wav");
            if (!anyWav.isEmpty()) { organized = c; break; }
        }
    }
    auto classDirs = organized.isDirectory() ? organized.findChildFiles(juce::File::findDirectories, false)
                                             : juce::Array<juce::File>();
    std::sort(classDirs.begin(), classDirs.end(), [](const juce::File& a, const juce::File& b){ return a.getFileName() < b.getFileName(); });
    for (auto& d : classDirs)
    {
        auto files = d.findChildFiles(juce::File::findFiles, false, "*.wav");
        std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b){ return a.getFileName() < b.getFileName(); });
        for (auto& f : files)
            out.push_back({ f.getFileNameWithoutExtension(), f, 3, d.getFileName() });
    }
    if (out.size() == 1)
    {
        // fallback: pasta original do REAPER (Data/amp_models, plana) em caminhos comuns
        juce::File dir;
        {
            auto home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
            juce::Array<juce::File> candidates;
            if (auto* env = std::getenv("REAPER_DATA_DIR"); env != nullptr && juce::String(env).isNotEmpty())
            {
                candidates.add(juce::File(juce::String(env)).getChildFile("Data/amp_models"));
                candidates.add(juce::File(juce::String(env)).getChildFile("amp_models"));
            }
            candidates.add(home.getChildFile(".config/REAPER/Data/amp_models"));
            candidates.add(home.getChildFile("REAPER/Data/amp_models"));
            candidates.add(home.getChildFile("opt/REAPER/Data/amp_models"));
            candidates.add(juce::File("/opt/REAPER/Data/amp_models"));
            candidates.add(juce::File("/usr/local/share/REAPER/Data/amp_models"));
            for (auto& c : candidates) if (c.isDirectory()) { dir = c; break; }
        }
        auto found = dir.findChildFiles(juce::File::findFiles, false, "*.wav");
        std::vector<juce::File> files(found.begin(), found.end());
        std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b){ return a.getFileName() < b.getFileName(); });
        for (auto& f : files)
            out.push_back({ f.getFileNameWithoutExtension(), f, 3, brandOf(f.getFileNameWithoutExtension()) });
    }
    return out;
}


void BaixoEBPAudioProcessor::loadAmpModel(int index)
{
    // so carrega arquivo encontrado em disco; item fora da lista nem chega aqui
    auto models = ampModels();
    if (index < 1 || index >= (int) models.size()) return;
    auto& m = models[(size_t) index];
    if (m.kind == 3 && m.file.existsAsFile())
        convolver.loadImpulseResponse(m.file, juce::dsp::Convolution::Stereo::yes,
                                      juce::dsp::Convolution::Trim::yes, 0,
                                      juce::dsp::Convolution::Normalise::no);
}

BaixoEBPAudioProcessor::BaixoEBPAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), false)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMS", createParameterLayout())
{
    for (auto& a : noteActive) a.store(false);
    for (auto& a : pedalDown) a.store(false);
    // Biblioteca padrao da instalacao do usuario — caminho salvo no projeto tem prioridade.
    // BAIXOEBP_SFZ (ambiente) forca uma biblioteca — util p/ testes de render.
    if (auto* env = std::getenv("BAIXOEBP_SFZ"); env != nullptr && juce::String(env).isNotEmpty())
        loadSamplesAsync(juce::File(juce::String(env)));
    else
    {
        auto def = getSamplesRoot().getChildFile("Growlybass/Variacoes/growlybass_clean.sfz");
        if (!def.existsAsFile())
        {
            auto found = getSamplesRoot().findChildFiles(juce::File::findFiles, true, "*.sfz");
            for (auto& f : found)
                if (f.getFileName().equalsIgnoreCase("growlybass_clean.sfz")) { def = f; break; }
            if (!def.existsAsFile() && !found.isEmpty()) def = found[0];
        }
        loadSamplesAsync(def);
    }
}

BaixoEBPAudioProcessor::~BaixoEBPAudioProcessor()
{
    shuttingDown.store(true);
    if (loadThread.joinable()) loadThread.join();
}

juce::String BaixoEBPAudioProcessor::noteNamePt(int midi)
{
    static const char* names[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    int oct = midi / 12 - 1;
    return juce::String(names[((midi % 12) + 12) % 12]) + juce::String(oct);
}

void BaixoEBPAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSR = sampleRate;
    lpStateL = lpStateR = 0.0f;
    for (auto& v : voices) v.active = false;
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32) juce::jmax(1, samplesPerBlock);
    spec.numChannels = (juce::uint32) getTotalNumOutputChannels();
    convolver.prepare(spec);
    convolver.reset();
    float ampF = *apvts.getRawParameterValue("ampmodel");
    int idx = juce::roundToInt(ampF);
    lastAmpModel.store(idx);
    if (idx > 0) loadAmpModel(idx);
}

void BaixoEBPAudioProcessor::releaseResources() { for (auto& v : voices) v.active = false; }

bool BaixoEBPAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono() ||
           layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}


// ------------------------------------------------------------------ SFZ (parser simples)
// Expande #include (recursivo). Caminhos de sample sao relativos ao .sfz principal.
static juce::File libraryRootOf(const juce::File& f, const juce::File& samplesRoot)
{
    auto dir = f.getParentDirectory();
    while (dir != samplesRoot && dir.getParentDirectory() != dir && dir.getParentDirectory() != samplesRoot.getParentDirectory())
        dir = dir.getParentDirectory();
    return dir.getParentDirectory() == samplesRoot ? dir : samplesRoot;
}

// Resolve caminho relativo de .sfz: pasta do arquivo, ancestrais ate a biblioteca,
// e por ultimo busca pelo nome do arquivo na arvore da biblioteca.
static juce::File resolveSFZPath(const juce::File& baseDir, const juce::String& relRaw, const juce::File& topSFZ, const juce::File& samplesRoot)
{
    auto rel = relRaw.replace("\\", "/");
    auto direct = baseDir.getChildFile(rel);
    if (direct.existsAsFile()) return direct;
    auto libRoot = libraryRootOf(topSFZ, samplesRoot);
    auto dir = baseDir;
    while (dir != libRoot && dir.getParentDirectory() != dir)
    {
        dir = dir.getParentDirectory();
        auto cand = dir.getChildFile(rel);
        if (cand.existsAsFile()) return cand;
        if (dir == libRoot) break;
    }
    auto fname = juce::File(rel).getFileName();
    auto found = libRoot.findChildFiles(juce::File::findFiles, true, fname);
    if (!found.isEmpty()) return found[0];
    return direct;
}

static void expandSFZIncludes(const juce::File& file, const juce::File& topSFZ, const juce::File& samplesRoot, int depth, juce::StringArray& outLines)
{
    if (depth > 5) return;
    auto text = file.loadFileAsString();
    for (auto& line : juce::StringArray::fromLines(text))
    {
        auto t = line.trim();
        if (t.startsWith("#include"))
        {
            auto q1 = t.indexOfChar('"');
            auto q2 = t.lastIndexOfChar('"');
            if (q1 >= 0 && q2 > q1)
            {
                auto inc = resolveSFZPath(file.getParentDirectory(), t.substring(q1 + 1, q2), topSFZ, samplesRoot);
                expandSFZIncludes(inc, topSFZ, samplesRoot, depth + 1, outLines);
                continue;
            }
        }
        outLines.add(line);
    }
}

struct SFZRegionItem { juce::File sampleFile; int root = 60; int layer = 2; int artic = 0; int lo = 0; int hi = 127; };

static std::vector<SFZRegionItem> parseSFZFile(const juce::File& sfzFile, const juce::File& samplesRoot)
{
    std::vector<SFZRegionItem> result;
    juce::StringArray lines;
    expandSFZIncludes(sfzFile, sfzFile, samplesRoot, 0, lines);
    const juce::File baseDir = sfzFile.getParentDirectory();

    std::map<juce::String, juce::String> globalDefs, groupDefs, region;
    bool inRegion = false;

    auto flushRegion = [&]()
    {
        if (!inRegion) return;
        std::map<juce::String, juce::String> op = globalDefs;
        for (auto& kv : groupDefs) op[kv.first] = kv.second;
        for (auto& kv : region) op[kv.first] = kv.second;
        region.clear();

        auto get = [&](const char* k) { auto it = op.find(k); return it == op.end() ? juce::String() : it->second; };
        auto getInt = [&](const char* k, int dflt) { auto v = get(k); return v.isEmpty() ? dflt : v.getIntValue(); };

        if (op.count("keyswitch") || op.count("keyswitch_up") || op.count("keyswitch_down")) return;
        juce::String sample = get("sample").trim();
        if (sample.startsWith("\"") && sample.endsWith("\"") && sample.length() >= 2) sample = sample.substring(1, sample.length() - 1);
        sample = sample.replace("\\", "/");
        if (sample.isEmpty()) return;
        juce::String low = sample.toLowerCase();
        if (low.contains("noise") || low.contains("scrape")) return;

        int root = getInt("pitch_keycenter", -1);
        if (root < 0) root = getInt("key", -1);
        if (root < 0) root = getInt("lokey", 60);
        if (root > 84) return; // teclas de gatilho (scrape etc.)
        int loVel = getInt("lovel", 1), hiVel = getInt("hivel", 127);
        int midVel = (loVel + hiVel) / 2;
        int layer = (hiVel - loVel >= 120) ? 2 : (midVel < 40 ? 0 : (midVel < 70 ? 1 : (midVel < 95 ? 2 : 3)));
        int artic = 0;
        if (low.contains("stac")) artic = 1;
        else if (low.contains("_rel") || low.contains("/rel/") || low.endsWith("_rel.wav")) artic = 2;
        else if (low.contains("/ghost/") || low.contains("/btb") || low.contains("/fake_")) artic = 3; // articulacao extra (ghost/btb/fake): nao misturar no sustain

        int zlo = getInt("lokey", -1), zhi = getInt("hikey", -1);
        int kkey = getInt("key", -1);
        if (kkey >= 0) { zlo = zhi = kkey; }
        if (zlo < 0) zlo = root;
        if (zhi < 0) zhi = root;
        result.push_back({ resolveSFZPath(baseDir, sample, sfzFile, samplesRoot), root, layer, artic, zlo, zhi });
    };

    for (auto& rawLine : lines)
    {
        juce::String line = rawLine;
        int cpos = line.indexOf("//");
        if (cpos >= 0) line = line.substring(0, cpos);
        line = line.trim();
        if (line.isEmpty()) continue;
        auto applyOpcodes = [&](const juce::String& text, std::map<juce::String, juce::String>& target)
        {
            for (auto& token : juce::StringArray::fromTokens(text, " \t", "\"\""))
            {
                int eq = token.indexOfChar('=');
                if (eq <= 0) continue;
                target[token.substring(0, eq).trim().toLowerCase()] = token.substring(eq + 1).trim();
            }
        };
        if (line.startsWith("<"))
        {
            auto header = line.toLowerCase();
            juce::String rest = line.substring(line.indexOfChar('>') + 1);
            if (header.startsWith("<region>")) { flushRegion(); inRegion = true; applyOpcodes(rest, region); }
            else if (header.startsWith("<group>")) { flushRegion(); inRegion = false; groupDefs.clear(); applyOpcodes(rest, groupDefs); }
            else if (header.startsWith("<global>") || header.startsWith("<master>")) { flushRegion(); inRegion = false; applyOpcodes(rest, globalDefs); }
            continue;
        }
        applyOpcodes(line, inRegion ? region : groupDefs);
    }
    flushRegion();
    return result;
}

juce::File BaixoEBPAudioProcessor::defaultSamplesRoot()
{
    if (auto* env = std::getenv("BAIXOEBP_SAMPLES"); env != nullptr && juce::String(env).isNotEmpty())
        return juce::File(juce::String(env));
    auto home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    const juce::File candidates[] = { home.getChildFile(".local/share/BaixoEBP/Samples"),
                                      juce::File("/usr/local/share/BaixoEBP/Samples"),
                                      juce::File("/opt/BaixoEBP/Samples") };
    for (auto& c : candidates)
    {
        if (!c.isDirectory()) continue;
        // valida mesmo: tem algum .sfz (esqueleto vazio nao conta)
        auto sfzs = c.findChildFiles(juce::File::findFiles, true, "*.sfz");
        if (!sfzs.isEmpty()) return c;
    }
    return candidates[0];
}

// Garante a hierarquia padrao <raiz>/<Biblioteca>/Variacoes mesmo com a pasta vazia/nova
static void ensureSamplesStructure(const juce::File& root)
{
    static const char* libs[] = { "Growlybass", "Fashionbass", "Swagbass", "Pastabass", "BassYR-FreePats", "BlackAndBlueBasses" };
    for (auto* lib : libs)
        root.getChildFile(lib).getChildFile("Variacoes").createDirectory();
}

juce::File BaixoEBPAudioProcessor::getSamplesRoot() const
{
    if (auto* env = std::getenv("BAIXOEBP_SAMPLES"); env != nullptr && juce::String(env).isNotEmpty())
        return juce::File(juce::String(env));
    {
        std::lock_guard<std::mutex> l(rootMutex);
        if (chosenRoot.isNotEmpty() && juce::File(chosenRoot).isDirectory())
            return juce::File(chosenRoot);
    }
    auto root = defaultSamplesRoot();
    ensureSamplesStructure(root);
    return root;
}

void BaixoEBPAudioProcessor::setSamplesRootChoice(const juce::File& dir)
{
    std::lock_guard<std::mutex> l(rootMutex);
    chosenRoot = dir.getFullPathName();
}

// ------------------------------------------------------------------ samples
void BaixoEBPAudioProcessor::loadSamplesAsync(const juce::File& rootFolder)
{
    {
        std::lock_guard<std::mutex> l(rootMutex);
        sampleRoot = rootFolder.isDirectory() ? rootFolder.getFullPathName() : rootFolder.getParentDirectory().getFullPathName();
        sampleFile = rootFolder.getFileExtension().equalsIgnoreCase(".sfz") ? rootFolder.getFullPathName() : juce::String();
    }
    sampleMin.store(-1); sampleMax.store(-1); hasSustain.store(false);
    if (loadThread.joinable()) loadThread.join();
    loadThread = std::thread([this, rootFolder]()
    {
        if (rootFolder.getFileExtension().equalsIgnoreCase(".sfz"))
        {
            auto regions = parseSFZFile(rootFolder, getSamplesRoot());
            if (!std::any_of(regions.begin(), regions.end(), [](const SFZRegionItem& r) { return r.artic <= 1; }))
                for (auto& r : regions) if (r.artic == 3) r.artic = 0; // patch so de ghost/btb: toca ele mesmo
            { // faixa das zonas ja vale antes do carregamento dos WAVs; pool unico de articulacao
                bool has0 = std::any_of(regions.begin(), regions.end(), [](const SFZRegionItem& r) { return r.artic == 0; });
                hasSustain.store(has0);
                int pool = has0 ? 0 : 1;
                int loC = 999, hiC = -1;
                for (auto& r : regions) if (r.artic == pool) { loC = std::min(loC, r.lo); hiC = std::max(hiC, r.hi); }
                if (hiC >= 0) { sampleMin.store(juce::jmax(0, loC)); sampleMax.store(juce::jmin(127, hiC)); }
            }
            std::sort(regions.begin(), regions.end(), [](const SFZRegionItem& a, const SFZRegionItem& b)
            {
                if (a.artic != b.artic) return a.artic < b.artic;
                int da = std::abs(a.layer - 2), db = std::abs(b.layer - 2);
                if (da != db) return da < db;
                return a.root < b.root;
            });
            juce::AudioFormatManager fmt;
            fmt.registerBasicFormats();
            {
                std::lock_guard<std::mutex> l(libraryMutex);
                library.clear();
            }
            std::map<std::tuple<int,int,int>, int> perKeyCount;
            int loaded = 0;
            const int loadPool = hasSustain.load() ? 0 : 1;
            for (auto& r : regions)
            {
                if (r.artic != loadPool && r.artic != 2) continue; // so a articulacao do kit (+ releases)
                if (shuttingDown.load()) return;
                auto key = std::make_tuple(r.artic, r.root, r.layer);
                if (perKeyCount[key] >= 2) continue; // ate 2 round-robins por nota/camada
                if (!r.sampleFile.existsAsFile()) continue;
                std::unique_ptr<juce::AudioFormatReader> reader(fmt.createReaderFor(r.sampleFile));
                if (reader == nullptr) continue;
                auto sp = std::make_shared<SampleBuffer>();
                sp->rootNote = r.root; sp->layer = r.layer; sp->articulation = r.artic; sp->zoneLo = r.lo; sp->zoneHi = r.hi;
                sp->fileSR = reader->sampleRate;
                sp->buffer.setSize(1, (int) reader->lengthInSamples);
                reader->read(&sp->buffer, 0, (int) reader->lengthInSamples, 0, true, false);
                { std::lock_guard<std::mutex> l(libraryMutex); library[key].push_back(sp); }
                ++perKeyCount[key];
                loadedCount.store(++loaded);
                usingFallback.store(false);
            }
            finishLoading(loaded);
            return;
        }

        std::vector<juce::File> files;
        if (rootFolder.isDirectory())
            { auto fnd = rootFolder.findChildFiles(juce::File::findFiles, true, "*.wav"); files.assign(fnd.begin(), fnd.end()); }

        struct Item { juce::File file; int center, layer, artic; };
        std::vector<Item> items;
        for (auto& f : files)
        {
            auto tokens = juce::StringArray::fromTokens(f.getFileNameWithoutExtension().toLowerCase(), "_", "");
            if (tokens.size() < 2) continue;
            int center = -1;
            if (!parseNoteToken(tokens[0].trim(), center)) continue;
            juce::String parent = f.getParentDirectory().getFileName().toLowerCase();
            juce::String t1 = tokens[1].trim();
            int artic = 0, layer = 2;
            if (parent == "release") { artic = 2; layer = 2; }
            else if (parent == "ghost" || parent.startsWith("btb") || parent.startsWith("fake")) { artic = 3; layer = 2; }
            else if (parent == "staccato" || t1 == "staccato") { artic = 1; layer = 2; }
            else if (t1 == "pp") layer = 0;
            else if (t1 == "p") layer = 1;
            else if (t1 == "ff") layer = 3;
            else if (t1 == "f") layer = 2;
            else if (parent != "sustain") continue;
            items.push_back({ f, center, layer, artic });
        }

        {
            bool has0 = std::any_of(items.begin(), items.end(), [](const Item& it) { return it.artic == 0; });
            hasSustain.store(has0);
            int pool = has0 ? 0 : 1;
            int loC = 999, hiC = -1;
            for (auto& it : items) if (it.artic == pool) { loC = std::min(loC, it.center - 2); hiC = std::max(hiC, it.center + 2); }
            if (hiC >= 0) { sampleMin.store(juce::jmax(0, loC)); sampleMax.store(juce::jmin(127, hiC)); }
        }

        juce::AudioFormatManager formatManager;
        formatManager.registerBasicFormats();
        int loaded = 0;
        {
            std::lock_guard<std::mutex> l(libraryMutex);
            library.clear();
        }
        const int loadPoolF = hasSustain.load() ? 0 : 1;
        for (auto& it : items)
        {
            if (it.artic != loadPoolF && it.artic != 2) continue;
            if (shuttingDown.load()) return;
            std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(it.file));
            if (reader == nullptr) continue;
            auto sp = std::make_shared<SampleBuffer>();
            sp->rootNote = it.center;
            sp->zoneLo = it.center - 2; sp->zoneHi = it.center + 2;
            sp->layer = it.layer;
            sp->articulation = it.artic;
            sp->fileSR = reader->sampleRate;
            sp->buffer.setSize(1, (int) reader->lengthInSamples);
            reader->read(&sp->buffer, 0, (int) reader->lengthInSamples, 0, true, false);
            {
                std::lock_guard<std::mutex> l(libraryMutex);
                library[{ it.artic, it.center, it.layer }].push_back(sp);
            }
            ++loaded;
            loadedCount.store(loaded);
            usingFallback.store(false);
        }
        finishLoading(loaded);
    });
}


// Estima (em semitons, arredondado) quanto a fundamental real do sample difere
// do root rotulado. Usado para detectar bibliotecas em pitch escrito (Karoryfer:
// amostras gravadas uma oitava abaixo do pitch_keycenter).
static int estimatePitchOffsetSemitones(const juce::AudioBuffer<float>& buffer, double fileSR, int rootNote, double* ratio21Out = nullptr)
{
    const float* data = buffer.getReadPointer(0);
    const int len = buffer.getNumSamples();
    if (len < (int) (fileSR * 0.2) || fileSR <= 0) return INT_MIN;
    const int ds = fileSR > 30000 ? 4 : 1;
    const double sr2 = fileSR / ds;
    const int start = juce::jmin(len - 1, (int) (0.08 * fileSR));
    const int segLen = juce::jmin((int) (0.42 * fileSR), len - start) / ds;
    if (segLen < 512) return INT_MIN;

    constexpr int N = 16384;
    std::vector<std::complex<float>> x(N);
    for (int i = 0; i < segLen && i < N; ++i)
    {
        float v = 0.0f;
        for (int k = 0; k < ds; ++k) v += data[start + i * ds + k];
        v /= (float) ds;
        float win = 0.5f - 0.5f * (float) std::cos(2.0 * juce::MathConstants<double>::pi * i / juce::jmax(1, segLen - 1));
        x[(size_t) i] = { v * win, 0.0f };
    }
    // FFT radix-2 iterativa
    for (int i = 1, j = 0; i < N; ++i)
    {
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(x[(size_t) i], x[(size_t) j]);
    }
    for (int size = 2; size <= N; size <<= 1)
    {
        float ang = -2.0f * (float) juce::MathConstants<double>::pi / (float) size;
        std::complex<float> wn(std::cos(ang), std::sin(ang));
        for (int i = 0; i < N; i += size)
        {
            std::complex<float> w(1.0f, 0.0f);
            for (int k = 0; k < size / 2; ++k)
            {
                auto u = x[(size_t) (i + k)];
                auto v = x[(size_t) (i + k + size / 2)] * w;
                x[(size_t) (i + k)] = u + v;
                x[(size_t) (i + k + size / 2)] = u - v;
                w *= wn;
            }
        }
    }
    auto magAt = [&](double freq)
    {
        double pos = freq * (double) N / sr2;
        int k0 = (int) std::floor(pos);
        if (k0 < 1 || k0 >= N / 2 - 1) return 0.0;
        double frac = pos - k0;
        double a = std::abs(x[(size_t) k0]), b = std::abs(x[(size_t) k0 + 1]);
        return a * (1.0 - frac) + b * frac;
    };
    double fExpect = 440.0 * std::pow(2.0, (rootNote - 69) / 12.0);
    double bestScore = -1.0; int bestOff = 0;
    for (int off = -24; off <= 24; ++off)
    {
        double f = fExpect * std::pow(2.0, off / 12.0);
        double score = 0.0;
        for (int h = 1; h <= 6; ++h)
        {
            if (f * h >= sr2 / 2.0) break;
            score += magAt(f * h) / std::pow((double) h, 0.8);
        }
        if (score > bestScore) { bestScore = score; bestOff = off; }
    }
    if (ratio21Out != nullptr)
    {
        double f0 = fExpect * std::pow(2.0, bestOff / 12.0);
        auto magAt = [&](double freq)
        {
            double pos = freq * (double) N / sr2;
            int k0 = (int) std::floor(pos);
            if (k0 < 1 || k0 >= N / 2 - 1) return 0.0;
            double frac = pos - k0;
            double a = std::abs(x[(size_t) k0]), b = std::abs(x[(size_t) k0 + 1]);
            return a * (1.0 - frac) + b * frac;
        };
        double mf = magAt(f0);
        *ratio21Out = mf > 0.0 ? magAt(2.0 * f0) / mf : 0.0;
    }
    return bestOff;
}

void BaixoEBPAudioProcessor::finishLoading(int loaded)
{
    if (loaded == 0) { usingFallback.store(true); return; }
    int loC = 999, hiC = -1;
    float mx = 0.0f;
    {
        std::lock_guard<std::mutex> l(libraryMutex);
        bool has0 = false;
        for (auto& kv : library) if (std::get<0>(kv.first) == 0 && !kv.second.empty()) { has0 = true; break; }
        hasSustain.store(has0);
        const int pool = has0 ? 0 : 1; // uma unica articulacao por kit: sustain, ou staccato se o patch so tiver ela
        for (auto& kv : library)
        {
            for (auto& sp : kv.second)
            {
                if (std::get<0>(kv.first) == pool) { loC = std::min(loC, sp->zoneLo); hiC = std::max(hiC, sp->zoneHi); }
                mx = std::max(mx, sp->buffer.getMagnitude(0, sp->buffer.getNumSamples()));
            }
        }
    }
    if (hiC >= 0) { sampleMin.store(juce::jmax(0, loC)); sampleMax.store(juce::jmin(127, hiC)); }
    if (mx > 0.01f) libraryTrim.store(juce::jlimit(0.25f, 2.5f, 0.7f / mx));

    // Deteccao de desvios por buffer: algumas bibliotecas foram gravadas em
    // pitch escrito (fundamental 12 semitons abaixo do pitch_keycenter). Isso e
    // a convencao da biblioteca inteira e deve ser mantida — mas takes isolados
    // fora do padrao (mediana) sao descartados do pool, pois causavam alternancia
    // de altura entre ataques repetidos da mesma nota.
    {
        std::vector<SamplePtr> poolBuffers;
        const int poolSel = hasSustain.load() ? 0 : 1;
        {
            std::lock_guard<std::mutex> l(libraryMutex);
            for (auto& kv : library)
                if (std::get<0>(kv.first) == poolSel)
                    for (auto& sp : kv.second) poolBuffers.push_back(sp);
        }
        std::vector<int> probeOffsets;
        std::map<const SampleBuffer*, int> measured;
        std::map<const SampleBuffer*, double> ratioOf;
        for (auto& sp : poolBuffers)
        {
            double r = 0.0;
            int off = estimatePitchOffsetSemitones(sp->buffer, sp->fileSR, sp->rootNote, &r);
            measured[sp.get()] = off;
            ratioOf[sp.get()] = r;
        }
        {
            std::map<int, bool> seenRoot;
            for (auto& sp : poolBuffers)
            {
                if (seenRoot.count(sp->rootNote)) continue;
                seenRoot[sp->rootNote] = true;
                auto it = measured.find(sp.get());
                if (it != measured.end() && it->second != INT_MIN) probeOffsets.push_back(it->second);
            }
        }
        if (probeOffsets.size() >= 3)
        {
            std::sort(probeOffsets.begin(), probeOffsets.end());
            int median = probeOffsets[probeOffsets.size() / 2];
            int excluded = 0;
            std::lock_guard<std::mutex> l(libraryMutex);
            for (auto& kv : library)
            {
                if (std::get<0>(kv.first) != poolSel) continue;
                auto& vec = kv.second;
                auto offOf = [&](const SamplePtr& sp) { auto it = measured.find(sp.get()); return it != measured.end() ? it->second : INT_MIN; };
                auto ratioOfBuf = [&](const SamplePtr& sp) { auto it = ratioOf.find(sp.get()); return it != ratioOf.end() ? it->second : 0.0; };
                bool hasGood = false;
                for (auto& sp : vec) if (offOf(sp) != INT_MIN && std::abs(offOf(sp) - median) < 2) { hasGood = true; break; }
                if (!hasGood) continue;
                // limpa: fundamentais claras (razao <= 0.9) e sem desvio de altura
                std::vector<SamplePtr> kept;
                for (auto& sp : vec)
                {
                    int off = offOf(sp);
                    bool outlier = off != INT_MIN && std::abs(off - median) >= 2;
                    if (!outlier) kept.push_back(sp);
                }
                if (kept.empty()) kept = vec;
                // ambiguos (2o harmonico >= fundamental): se sobrarem takes claros, eles vencem;
                // se todos forem ambiguos, fica so o mais claro (percepcao estavel a cada ataque)
                bool anyClear = false;
                for (auto& sp : kept) if (ratioOfBuf(sp) <= 0.9) { anyClear = true; break; }
                std::vector<SamplePtr> finalVec;
                if (anyClear)
                {
                    for (auto& sp : kept) { if (ratioOfBuf(sp) <= 0.9) finalVec.push_back(sp); else ++excluded; }
                }
                else if (kept.size() > 1)
                {
                    SamplePtr best = kept[0];
                    for (auto& sp : kept) if (ratioOfBuf(sp) < ratioOfBuf(best)) best = sp;
                    finalVec.push_back(best);
                    excluded += (int) kept.size() - 1;
                }
                else finalVec = kept;
                vec = finalVec;
            }
        if (std::getenv("BAIXOEBP_DEBUG_PITCH") != nullptr)
                std::fprintf(stderr, "[BaixoEBP] pitch: mediana=%d outliers_descartados=%d\n", median, excluded);
        }
    }
}

int BaixoEBPAudioProcessor::layerForVelocity(float vel01)
{
    if (vel01 < 0.35f) return 0;
    if (vel01 < 0.65f) return 1;
    if (vel01 < 0.88f) return 2;
    return 3;
}

BaixoEBPAudioProcessor::SamplePtr BaixoEBPAudioProcessor::pickSample(int midiNote, float vel01)
{
    // fora da faixa amostrada (.sfz): silencio, sem pitch-shift extremo nem synth
    if (loadedCount.load() > 0 && sampleMin.load() >= 0 && (midiNote < sampleMin.load() || midiNote > sampleMax.load()))
        return nullptr;
    // UMA articulacao por kit: sustain se houver, senao staccato (patch so-staccato).
    // Nunca mistura articulacoes dentro do mesmo kit.
    const int pool = hasSustain.load() ? 0 : 1;
    std::lock_guard<std::mutex> l(libraryMutex);
    int bestCenter = -1, bestDist = 1000;
    for (auto& kv : library)
    {
        if (std::get<0>(kv.first) != pool) continue;
        int dist = std::abs(std::get<1>(kv.first) - midiNote);
        if (dist < bestDist) { bestDist = dist; bestCenter = std::get<1>(kv.first); }
    }
    if (bestCenter < 0) return nullptr;
    int want = layerForVelocity(vel01);
    for (int d = 0; d <= 3; ++d)
    {
        for (int cand : { want - d, want + d })
        {
            if (cand < 0 || cand > 3) continue;
            auto it = library.find({ pool, bestCenter, cand });
            if (it != library.end() && !it->second.empty())
            {
                static thread_local std::mt19937 rng { std::random_device {}() };
                std::uniform_int_distribution<size_t> dist(0, it->second.size() - 1);
                return it->second[dist(rng)];
            }
        }
    }
    return nullptr;
}

BaixoEBPAudioProcessor::SamplePtr BaixoEBPAudioProcessor::pickRelease(int midiNote)
{
    std::lock_guard<std::mutex> l(libraryMutex);
    int bestCenter = -1, bestDist = 1000;
    for (auto& kv : library)
    {
        if (std::get<0>(kv.first) != 2) continue;
        int dist = std::abs(std::get<1>(kv.first) - midiNote);
        if (dist < bestDist) { bestDist = dist; bestCenter = std::get<1>(kv.first); }
    }
    if (bestCenter < 0) return nullptr;
    auto it = library.find({ 2, bestCenter, 2 });
    if (it == library.end() || it->second.empty()) return nullptr;
    static thread_local std::mt19937 rng { std::random_device {}() };
    std::uniform_int_distribution<size_t> dist(0, it->second.size() - 1);
    return it->second[dist(rng)];
}

// ------------------------------------------------------------------ GUI queue
void BaixoEBPAudioProcessor::guiNoteOn(int note, int velocity)
{
    std::lock_guard<std::mutex> l(guiMutex);
    guiQueue.push_back({ 1, note, juce::jlimit(1, 127, velocity) });
}
void BaixoEBPAudioProcessor::guiNoteOff(int note)
{
    std::lock_guard<std::mutex> l(guiMutex);
    guiQueue.push_back({ 2, note, 0 });
}

// ------------------------------------------------------------------ vozes
void BaixoEBPAudioProcessor::handleNoteOn(int note, int velocity, int channel)
{
    noteActive[note].store(true);
    lastNote.store(note);
    lastVelocity.store(velocity);

    float vel01 = velocity / 127.0f;

    // decide o sample antes de ocupar a voz: fora da faixa = silencio (sem synth)
    auto picked = pickSample(note, vel01);
    if (picked == nullptr && loadedCount.load() > 0) return;

    Voice* voice = nullptr;
    for (auto& v : voices) if (v.active && v.note == note && v.channel == channel) { v.active = false; }
    for (auto& v : voices) if (!v.active) { voice = &v; break; }
    if (voice == nullptr)
    {
        voice = &voices[0];
        float oldest = 1e30f;
        for (auto& v : voices) if (v.age < oldest) { oldest = (float) v.age; voice = &v; }
    }

    voice->active = true;
    voice->note = note;
    voice->channel = channel;
    voice->velocity = vel01;
    voice->age = 0.0;
    voice->releasing = false;
    voice->sustainedPending = false;
    voice->releasePlaying = false;
    voice->fadeGain = 1.0f;
    voice->freq = noteFrequency(note);
    voice->synthPhase = 0.0;
    voice->sample = picked;
    voice->releaseSample = nullptr;
    voice->pos = 0.0;
    if (voice->sample != nullptr)
    {
        double pitchRatio = std::pow(2.0, (note - voice->sample->rootNote) / 12.0);
        voice->step = pitchRatio * voice->sample->fileSR / currentSR;
    }
    else
    {
        voice->step = 1.0;
    }
}

void BaixoEBPAudioProcessor::startVoiceRelease(Voice& v)
{
    v.releasing = true;
    v.sustainedPending = false;
    noteActive[v.note].store(false);
    float relAmt = *apvts.getRawParameterValue("release");
    auto rel = (v.sample != nullptr && relAmt > 0.01f) ? pickRelease(v.note) : nullptr;
    if (rel != nullptr)
    {
        v.releaseSample = rel;
        v.releasePlaying = true;
        v.age = 0.0;
        v.pos = 0.0;
        double pitchRatio = std::pow(2.0, (v.note - rel->rootNote) / 12.0);
        v.step = pitchRatio * rel->fileSR / currentSR;
        v.relGain = 0.25f + 0.75f * relAmt;
    }
    else
    {
        v.releasePlaying = false;
    }
}

void BaixoEBPAudioProcessor::handleNoteOff(int note, int channel)
{
    bool sustained = false;
    for (auto& v : voices)
    {
        if (!v.active || v.note != note || v.channel != channel || v.releasing) continue;
        if (channel >= 0 && channel < 16 && pedalDown[channel].load())
        {
            v.sustainedPending = true; // pedal segura a nota: nao solta agora
            sustained = true;
        }
        else
        {
            startVoiceRelease(v);
        }
    }
    if (!sustained) noteActive[note].store(false);
}

void BaixoEBPAudioProcessor::handlePedal(int channel, bool down)
{
    if (channel < 0 || channel > 15) return;
    pedalDown[channel].store(down);
    if (down) return;
    // pedal soltou: libera tudo o que estava pendurado neste canal
    for (auto& v : voices)
        if (v.active && v.channel == channel && v.sustainedPending && !v.releasing)
            startVoiceRelease(v);
}

void BaixoEBPAudioProcessor::renderSegment(juce::AudioBuffer<float>& buffer, int start, int numSamples)
{
    if (numSamples <= 0) return;
    auto* left = buffer.getWritePointer(0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : left;
    const double sr = currentSR;

    for (auto& v : voices)
    {
        if (!v.active) continue;
        const float velGain = std::pow(v.velocity, 1.4f) * 1.15f;
        float* outL = left + start;
        float* outR = right + start;

        if (v.releasePlaying && v.releaseSample != nullptr)
        {
            const auto* data = v.releaseSample->buffer.getReadPointer(0);
            const int len = v.releaseSample->buffer.getNumSamples();
            const int fadeSamples = juce::jmax(1, (int) (0.30 * sr));
            for (int i = 0; i < numSamples && v.active; ++i)
            {
                int idx = (int) v.pos;
                if (idx >= len) { v.active = false; break; }
                double frac = v.pos - idx;
                double s = data[idx] * (1.0 - frac) + (idx + 1 < len ? data[idx + 1] * frac : 0.0);
                double relAge = v.age;
                float env = (float) (velGain * v.relGain * std::min(1.0, relAge / fadeSamples) *
                                     std::exp(-relAge / (0.35 * sr)));
                float val = (float) s * env;
                outL[i] += val; if (right != left) outR[i] += val;
                v.pos += v.step;
            }
            if (v.active && v.pos >= len) v.active = false;
            continue;
        }

        if (v.sample != nullptr)
        {
            const auto* data = v.sample->buffer.getReadPointer(0);
            const int len = v.sample->buffer.getNumSamples();
            const int attack = juce::jmax(1, (int) (0.004 * sr));
            const int tailFade = juce::jmax(1, (int) (0.02 * sr));
            for (int i = 0; i < numSamples && v.active; ++i)
            {
                int idx = (int) v.pos;
                if (idx >= len) { v.active = false; break; }
                double frac = v.pos - idx;
                double s = data[idx] * (1.0 - frac) + (idx + 1 < len ? data[idx + 1] * frac : 0.0);
                float env = velGain * 0.9f;
                env *= (float) std::min(1.0, v.age / attack);
                if (len - idx < tailFade) env *= (float) (len - idx) / tailFade;
                if (v.releasing) { v.fadeGain *= (float) std::exp(-1.0 / (0.035 * sr)); env *= v.fadeGain; if (v.fadeGain < 0.002f) v.active = false; }
                float val = (float) s * env;
                outL[i] += val; if (right != left) outR[i] += val;
                v.pos += v.step;
                ++v.age;
            }
        }
        else
        {
            // synth fallback: baixo senooidal com harmonicos (sem samples carregados)
            const double w = 2.0 * juce::MathConstants<double>::pi * v.freq / sr;
            const int attack = juce::jmax(1, (int) (0.005 * sr));
            for (int i = 0; i < numSamples && v.active; ++i)
            {
                v.synthPhase += w;
                if (v.synthPhase > 2.0 * juce::MathConstants<double>::pi) v.synthPhase -= 2.0 * juce::MathConstants<double>::pi;
                double ph = v.synthPhase;
                double s = std::sin(ph) + 0.45 * std::sin(2 * ph) + 0.18 * std::sin(3 * ph) + 0.07 * std::sin(5 * ph);
                float env = velGain * 0.55f * (float) std::min(1.0, v.age / attack);
                env *= (float) (0.82 + 0.18 * std::exp(-v.age / (0.25 * sr)));
                if (v.releasing) { v.fadeGain *= (float) std::exp(-1.0 / (0.08 * sr)); env *= v.fadeGain; if (v.fadeGain < 0.002f) v.active = false; }
                float val = (float) s * env;
                outL[i] += val; if (right != left) outR[i] += val;
                ++v.age;
            }
        }
    }

}

// ------------------------------------------------------------------ bloco
void BaixoEBPAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    buffer.clear();

    float volDb = *apvts.getRawParameterValue("volume");
    float masterGain = juce::Decibels::decibelsToGain(volDb) * libraryTrim.load();
    float tone01 = *apvts.getRawParameterValue("tone");
    double cutoff = 400.0 * std::pow(14000.0 / 400.0, tone01);
    float lpCoeff = (float) (1.0 - std::exp(-juce::MathConstants<double>::twoPi * cutoff / currentSR));
    lpCoeff = juce::jlimit(0.001f, 1.0f, lpCoeff);

    {
        std::lock_guard<std::mutex> l(guiMutex);
        for (auto& e : guiQueue)
        {
            if (e.type == 1) handleNoteOn(e.note, e.velocity, 0);
            else handleNoteOff(e.note, 0);
        }
        guiQueue.clear();
    }

    int pos = 0;
    juce::MidiBuffer::Iterator it(midiMessages);
    juce::MidiMessage msg;
    int samp = 0;
    while (it.getNextEvent(msg, samp))
    {
        samp = juce::jlimit(0, total, samp);
        if (samp > pos) { renderSegment(buffer, pos, samp - pos); pos = samp; }
        int ch = msg.getChannel() - 1;
        if (msg.isNoteOn() && msg.getVelocity() > 0)
            handleNoteOn(msg.getNoteNumber(), msg.getVelocity(), ch);
        else if (msg.isNoteOff() || (msg.isNoteOn() && msg.getVelocity() == 0))
            handleNoteOff(msg.getNoteNumber(), ch);
        else if (msg.isController() && msg.getControllerNumber() == 64)
            handlePedal(ch, msg.getControllerValue() >= 64);
        else if (msg.isAllNotesOff())
        {
            if (ch >= 0 && ch < 16) pedalDown[ch].store(false);
            for (int n = 0; n < 128; ++n) noteActive[n].store(false);
            for (auto& v : voices) if (v.active) { v.releasing = true; v.sustainedPending = false; v.releasePlaying = false; }
        }
    }
    if (pos < total) renderSegment(buffer, pos, total - pos);

    // ---- cadeia de amplificador: drive (tanh) -> preamp -> convolucao (amp/cab) -> tone -> volume
    {
        float ampF2 = *apvts.getRawParameterValue("ampmodel");
        int ampIdx = juce::roundToInt(ampF2);
        if (ampIdx != lastAmpModel.load()) { lastAmpModel.store(ampIdx); loadAmpModel(ampIdx); }

        auto* chL = buffer.getWritePointer(0);
        auto* chR = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : chL;
        float driveDb = *apvts.getRawParameterValue("drive");
        float preDb = *apvts.getRawParameterValue("preamp");
        float preLin = juce::Decibels::decibelsToGain(preDb);
        if (driveDb > 0.05f)
        {
            float g = juce::Decibels::decibelsToGain(driveDb);
            float norm = std::tanh(g);
            for (int i = 0; i < total; ++i)
            {
                chL[i] = std::tanh(chL[i] * g) / norm * preLin;
                if (chR != chL) chR[i] = std::tanh(chR[i] * g) / norm * preLin;
            }
        }
        else if (std::abs(preLin - 1.0f) > 0.001f)
        {
            for (int i = 0; i < total; ++i) { chL[i] *= preLin; if (chR != chL) chR[i] *= preLin; }
        }

        if (ampIdx > 0)
        {
            juce::dsp::AudioBlock<float> block(buffer);
            juce::dsp::ProcessContextReplacing<float> ctx(block);
            convolver.process(ctx);
        }

        // tone (lowpass 1 polo) + volume
        for (int i = 0; i < total; ++i)
        {
            float l = chL[i] * masterGain;
            float r = chR[i] * masterGain;
            lpStateL += lpCoeff * (l - lpStateL);
            lpStateR += lpCoeff * (r - lpStateR);
            chL[i] = lpStateL;
            if (chR != chL) chR[i] = lpStateR;
        }
    }
    midiMessages.clear();
}

juce::AudioProcessorEditor* BaixoEBPAudioProcessor::createEditor()
{
    return new BaixoEBPEditor(*this);
}

// ------------------------------------------------------------------ estado
void BaixoEBPAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("sampleRoot", getSampleRoot(), nullptr);
    state.setProperty("sampleFile", getSampleFile(), nullptr);
    state.setProperty("samplesRootChoice", getSamplesRootChoice(), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void BaixoEBPAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
    {
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
        if (auto* env = std::getenv("BAIXOEBP_SFZ"); env != nullptr && juce::String(env).isNotEmpty())
        {
            loadSamplesAsync(juce::File(juce::String(env)));
            return;
        }
        auto chosen = xml->getStringAttribute("samplesRootChoice");
        if (chosen.isNotEmpty() && juce::File(chosen).isDirectory())
            setSamplesRootChoice(juce::File(chosen));
        auto sfz = xml->getStringAttribute("sampleFile");
        if (sfz.isNotEmpty() && !juce::File(sfz).existsAsFile())
        {
            auto fname = juce::File(sfz).getFileName();
            auto found = getSamplesRoot().findChildFiles(juce::File::findFiles, true, fname);
            if (!found.isEmpty()) sfz = found[0].getFullPathName();
        }
        if (sfz.isNotEmpty() && juce::File(sfz).existsAsFile())
            loadSamplesAsync(juce::File(sfz));
        else
        {
            auto path = xml->getStringAttribute("sampleRoot");
            if (path.isNotEmpty() && juce::File(path).isDirectory())
                loadSamplesAsync(juce::File(path));
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BaixoEBPAudioProcessor();
}
