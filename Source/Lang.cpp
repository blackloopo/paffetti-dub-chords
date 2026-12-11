#include "Lang.h"
#include "BinaryData.h"
#include <atomic>
#include <map>

namespace lang
{
namespace
{
    std::atomic<int> current { EN };
    const char* const codes[count] = { "en", "it", "de", "es", "fr", "ja" };
    const char* const chips[count] = { "EN", "IT", "DE", "ES", "FR", "JP" };

    struct Table
    {
        std::map<juce::String, juce::StringArray> rows;   // inglese -> [it, de, es, fr, ja]
        Table()
        {
            auto json = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::lang_json, BinaryData::lang_jsonSize));
            if (auto* arr = json.getProperty ("strings", {}).getArray())
                for (auto& v : *arr)
                {
                    juce::StringArray t;
                    for (int l = 1; l < count; ++l) t.add (v.getProperty (codes[l], {}).toString());
                    rows[v.getProperty ("en", {}).toString()] = t;
                }
        }
    };
    const Table& table() { static const Table t; return t; }
}

int get() { return current.load(); }
void set (int l) { current = juce::jlimit (0, count - 1, l); }
juce::String code (int l) { return codes[juce::jlimit (0, count - 1, l)]; }
juce::String chip (int l) { return chips[juce::jlimit (0, count - 1, l)]; }

int fromCode (const juce::String& c)
{
    for (int l = 0; l < count; ++l) if (c.equalsIgnoreCase (codes[l])) return l;
    return EN;
}

juce::String tr (const char* english)
{
    const juce::String en = juce::String::fromUTF8 (english);
    const int l = current.load();
    if (l == EN) return en;
    auto& rows = table().rows;
    auto it = rows.find (en);
    if (it == rows.end()) return en;
    auto s = it->second[l - 1];
    return s.isNotEmpty() ? s : en;
}
}
