#pragma once
#include <juce_core/juce_core.h>

// Lingue dell'interfaccia. I testi stanno in Resources/lang.json (inglese = chiave).
// La scelta vale per tutte le istanze del plugin ed è salvata nelle impostazioni globali.
namespace lang
{
    enum { EN = 0, IT, DE, ES, FR, JA, count };
    int get();
    void set (int language);
    juce::String code (int language);            // "en", "it", ...
    juce::String chip (int language);            // "EN", "IT", ... per i pulsantini
    int fromCode (const juce::String& code);     // lingua sconosciuta = inglese
    juce::String tr (const char* english);       // testo nella lingua scelta; se manca resta l'inglese
}
#define TR(text) lang::tr (text)
