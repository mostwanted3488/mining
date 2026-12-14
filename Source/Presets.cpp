#include "Presets.h"
#include "BinaryData.h"

namespace mining
{
static float num (const juce::var& v, float def) { return (v.isDouble() || v.isInt() || v.isInt64()) ? (float) (double) v : def; }

static int waveFromString (const juce::String& s)
{
    if (s == "sine") return Sine;
    if (s == "square") return Square;
    if (s == "triangle") return Triangle;
    return Saw;
}

static juce::uint32 argb (int r, int g, int b, int a = 255)
{
    return ((juce::uint32) (a & 255) << 24) | ((juce::uint32) (r & 255) << 16) | ((juce::uint32) (g & 255) << 8) | (juce::uint32) (b & 255);
}

static juce::uint32 col (const juce::var& v)
{
    if (auto* a = v.getArray(); a != nullptr && a->size() >= 3)
        return argb ((int) (*a)[0], (int) (*a)[1], (int) (*a)[2]);
    return 0xffffffff;
}

static Recipe parseRecipe (const juce::var& p)
{
    Recipe r;
    if (auto* osc = p["osc"].getArray())
        for (auto& o : *osc)
        {
            OscDef d;
            d.wave   = waveFromString (o["w"].toString());
            d.unison = juce::jmax (1, (int) num (o["u"], 1));
            d.spread = num (o["sp"], 0);
            d.gain   = num (o["g"], 0.5f);
            d.octave = (int) num (o["o"], 0);
            d.detune = num (o["dt"], 0);
            r.osc.push_back (d);
        }
    if (p["fm"].isObject())
    {
        auto fm = p["fm"];
        r.hasFm = true; r.fmRatio = num (fm["r"], 1); r.fmIndex = num (fm["i"], 1); r.fmDecay = num (fm["dec"], 1); r.fmGain = num (fm["g"], 0.5f);
    }
    if (p["add"].isObject())
    {
        auto ad = p["add"];
        r.hasAdd = true; r.addDecay = num (ad["dec"], 1); r.addB = num (ad["B"], 0); r.addDet = num (ad["det"], 0);
        if (auto* parts = ad["p"].getArray())
            for (auto& pt : *parts)
                r.partials.push_back ({ num (pt[0], 1), num (pt[1], 1), num (pt[2], 1) });
        if (auto* h = ad["ham"].getArray(); h != nullptr && h->size() >= 2)
        { r.hasHammer = true; r.hamFreq = num ((*h)[0], 1000); r.hamGain = num ((*h)[1], 0.1f); }
    }
    auto pair = [&] (const char* key, bool& has, float& x, float& y)
    {
        if (auto* a = p[key].getArray(); a != nullptr && a->size() >= 2) { has = true; x = num ((*a)[0], 0); y = num ((*a)[1], 0); }
    };
    pair ("noise", r.hasNoise, r.noiseFreq, r.noiseGain);
    pair ("lfo", r.hasLfo, r.lfoRate, r.lfoDepth);
    pair ("vib", r.hasVib, r.vibRate, r.vibDepth);
    pair ("trem", r.hasTrem, r.tremRate, r.tremDepth);
    pair ("pd", r.hasPd, r.pdSemis, r.pdTime);
    if (auto* f = p["form"].getArray())
        for (auto& fo : *f) r.formants.push_back ({ num (fo[0], 500), num (fo[1], 0.5f) });
    r.cut = num (p["cut"], 1000); r.q = num (p["q"], 1); r.env = num (p["env"], 0);
    r.fa = num (p["fa"], 0.1f); r.fd = num (p["fd"], 1.2f); if (r.fd <= 0) r.fd = 1.2f;
    r.a = num (p["a"], 0.01f); r.dc = num (p["dc"], 1); r.s = num (p["s"], 1); r.r = num (p["r"], 1);
    r.rev = num (p["rev"], 0.5f); r.dly = num (p["dly"], 0.2f); r.vol = num (p["vol"], 0.5f);
    if (p["arp"].isObject())
    {
        auto a = p["arp"];
        r.arp.present = true;
        const juce::StringArray modes { "up", "down", "updown", "random", "played", "chord" };
        const juce::StringArray rates { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
        r.arp.mode = juce::jmax (0, modes.indexOf (a["m"].toString()));
        r.arp.rate = juce::jmax (0, rates.indexOf (a["r"].toString()));
        r.arp.octaves = juce::jlimit (1, 4, (int) num (a["o"], 2));
        r.arp.gate = num (a["g"], 0.5f);
        r.arp.swing = num (a["s"], 0);
    }
    return r;
}

static std::array<juce::uint32, 256> pixels (const juce::var& v)
{
    std::array<juce::uint32, 256> out {};
    if (auto* a = v.getArray(); a != nullptr && a->size() >= 1024)
        for (int i = 0; i < 256; ++i)
            out[(size_t) i] = argb ((int) (*a)[i * 4], (int) (*a)[i * 4 + 1], (int) (*a)[i * 4 + 2], (int) (*a)[i * 4 + 3]);
    return out;
}

static Bank load()
{
    Bank b;
    auto root = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::mining_data_json, BinaryData::mining_data_jsonSize));
    if (auto* obj = root["cats"].getDynamicObject())
        for (auto& p : obj->getProperties()) { b.categoryKeys.add (p.name.toString()); b.categoryNames.add (p.value.toString()); }
    if (auto* c = root["crack"].getArray())
        for (auto& pt : *c) b.crack.push_back ({ (int) pt[0], (int) pt[1] });
    b.pickaxe = pixels (root["pick"]);
    auto* norm = root["norm"].getArray();
    if (auto* mats = root["mats"].getArray())
        for (int i = 0; i < mats->size(); ++i)
        {
            auto& m = mats->getReference (i);
            Preset p;
            p.category = m["cat"].toString(); p.sound = m["snd"].toString(); p.block = m["block"].toString();
            p.hardness = juce::jmax (1, (int) m["hard"]);
            p.glow = col (m["glow"]);
            if (auto* cs = m["cols"].getArray()) for (auto& c : *cs) p.particleColours.push_back (col (c));
            if (p.particleColours.empty()) p.particleColours.push_back (p.glow);
            p.texture = pixels (m["tex"]);
            p.recipe = parseRecipe (m["p"]);
            p.norm = norm != nullptr && i < norm->size() ? num ((*norm)[i], 1) : 1.0f;
            b.presets.push_back (std::move (p));
        }
    return b;
}

const Bank& getBank()
{
    static const Bank bank = load();
    return bank;
}
} // namespace mining
