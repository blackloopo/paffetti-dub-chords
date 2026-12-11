#pragma once
// Riverbero a molla "TANK": modello a dispersione, come nei tank veri (il "drip").
// Idea di base: Välimäki, Parker, Abel - "Parametric Spring Reverberation Effect" (JAES, 2010).
// Ogni molla è un anello: catena di allpass "allungati" (le alte arrivano dopo le basse) ->
// passa-basso alla frequenza di transizione -> taglio dei bassi -> linea di ritardo un po' instabile.
// Nessuna dipendenza da JUCE: si può provare anche da solo.
#include <cmath>
#include <vector>
#include <cstdint>
#include <algorithm>

namespace dub
{
struct SpringTank
{
    static constexpr int numSprings = 3;

    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void lowpass (float fc, float q, float sr)
        {
            const float w = 6.283185307179586f * fc / sr, cs = std::cos (w), al = std::sin (w) / (2.0f * q), n = 1.0f / (1.0f + al);
            b0 = (1.0f - cs) * 0.5f * n; b1 = (1.0f - cs) * n; b2 = b0; a1 = -2.0f * cs * n; a2 = (1.0f - al) * n;
        }
        inline float process (float x) { float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        void reset() { z1 = z2 = 0; }
    };

    struct One
    {
        // carattere della molla
        float td = 0.045f;        // tempo di un giro (s)
        float fcTarget = 4300.0f; // sopra questa frequenza la molla non "suona"
        float a = 0.75f;          // quanta dispersione per stadio
        int   M = 72;             // stadi: più stadi = "drip" più lungo
        float gScale = 1.0f, panL = 1.0f, panR = 1.0f;

        // stato
        int K = 5, idx = 0;
        std::vector<float> ap;
        std::vector<float> dl; int w = 0, mask = 0;
        Biquad lp[4];
        float hpZ = 0, hpA = 0;
        float len = 1000, modDepth = 6;
        int echoLen = 200, outLen = 500, modCtr = 0, modPeriod = 2000;
        uint32_t seed = 22222;
        float modTarget = 0, m1 = 0, m2 = 0, modCoef = 0.001f;

        void prepare (float sr, uint32_t sd)
        {
            seed = sd;
            K = std::max (1, (int) std::lround (sr / (2.0f * fcTarget)));
            const float fc = sr / (2.0f * (float) K);
            ap.assign ((size_t) (M * K), 0.0f);
            int n = 1; while (n < (int) (sr * 0.12f) + 8) n <<= 1;
            dl.assign ((size_t) n, 0.0f); mask = n - 1; w = 0;
            static const float q[4] = { 0.5098f, 0.6013f, 0.9000f, 2.5629f };   // Butterworth di 8° ordine
            for (int i = 0; i < 4; ++i) lp[i].lowpass (fc * 0.92f, q[i], sr);
            hpA = 1.0f - std::exp (-6.283185307179586f * 70.0f / sr);
            // il giro completo dura td: tolgo il ritardo che la catena e il filtro hanno già alle basse frequenze
            const float apDc = (float) (M * K) * (1.0f - a) / (1.0f + a);
            const float lpDc = 5.126f / (6.283185307179586f * fc * 0.92f) * sr;
            len = std::max (16.0f, td * sr - apDc - lpDc);
            echoLen = std::max (4, (int) (len * 0.21f));
            outLen = std::max (2, (int) (len * 0.5f));
            modDepth = 0.00016f * sr;
            modPeriod = std::max (8, (int) (sr * 0.045f));
            modCoef = 1.0f - std::exp (-1.0f / (0.05f * sr));
            reset();
        }
        void reset()
        {
            std::fill (ap.begin(), ap.end(), 0.0f); std::fill (dl.begin(), dl.end(), 0.0f);
            for (auto& b : lp) b.reset();
            hpZ = 0; idx = 0; m1 = m2 = modTarget = 0; modCtr = 0;
        }
        inline float rnd() { seed = seed * 1664525u + 1013904223u; return (float) (seed >> 8) * (2.0f / 16777216.0f) - 1.0f; }

        inline float process (float in, float g)
        {
            // la lunghezza "respira" a caso: sparge gli echi, niente effetto pettine
            if (--modCtr <= 0) { modCtr = modPeriod; modTarget = rnd(); }
            m1 += modCoef * (modTarget - m1); m2 += modCoef * (m1 - m2);
            const float d = len + modDepth * m2;
            const float rp = (float) w - d; const float fl = std::floor (rp); const float fr = rp - fl; const int i0 = (int) fl;
            const float fb = dl[(size_t) (i0 & mask)] + fr * (dl[(size_t) ((i0 + 1) & mask)] - dl[(size_t) (i0 & mask)]);
            const float fbE = dl[(size_t) ((w - echoLen) & mask)];
            float x = in - g * gScale * (0.88f * fb + 0.12f * fbE);      // anello a segno invertito, come nella molla
            // dispersione
            float* p = ap.data() + idx;
            const float aa = a;
            for (int k = 0; k < M; ++k, p += K) { const float wd = *p; const float wv = x - aa * wd; x = aa * wv + wd; *p = wv; }
            if (++idx >= K) idx = 0;
            x = lp[3].process (lp[2].process (lp[1].process (lp[0].process (x))));
            hpZ += hpA * (x - hpZ); x -= hpZ;
            // la molla satura dolcemente quando la si spinge
            const float ax = std::abs (x);
            if (ax > 0.5f) x = (x < 0 ? -1.0f : 1.0f) * (0.5f + 0.5f * std::tanh ((ax - 0.5f) * 2.0f));
            dl[(size_t) w] = x; w = (w + 1) & mask;
            // il pickup sta all'altro capo: la prima onda arriva dopo mezzo giro
            return dl[(size_t) ((w - outLen) & mask)];
        }
    };

    One s[numSprings];
    float sr = 44100, inHpZ = 0, inHpA = 0, outHpZ[2] = { 0, 0 }, outHpA = 0;
    int model = 0;

    // model 0 = TANK (tre molle corte, tipo Space Echo), 1 = LONG (due molle lunghe più una, tipo ampli)
    void prepare (double rate, int m) { sr = (float) rate; model = m; configure(); }
    void configure()
    {
        //                 td       fc      a      M    gScale  panL   panR
        static const float tank[3][7] = { { 0.0372f, 4400.0f, 0.74f, 72, 1.00f, 1.00f, 0.15f },
                                          { 0.0447f, 3700.0f, 0.76f, 64, 0.985f, 0.15f, 1.00f },
                                          { 0.0561f, 5300.0f, 0.72f, 56, 0.97f, 0.70f, 0.40f } };
        static const float lng[3][7]  = { { 0.0612f, 4400.0f, 0.77f, 96, 1.00f, 1.00f, 0.15f },
                                          { 0.0743f, 3700.0f, 0.78f, 84, 0.99f, 0.15f, 1.00f },
                                          { 0.0868f, 4400.0f, 0.75f, 72, 0.98f, 0.40f, 0.70f } };
        const auto& t = model == 1 ? lng : tank;
        for (int i = 0; i < numSprings; ++i)
        {
            s[i].td = t[i][0]; s[i].fcTarget = t[i][1]; s[i].a = t[i][2]; s[i].M = (int) t[i][3];
            s[i].gScale = t[i][4]; s[i].panL = t[i][5]; s[i].panR = t[i][6];
            s[i].prepare (sr, 22222u + 7919u * (uint32_t) i);
        }
        inHpA = 1.0f - std::exp (-6.283185307179586f * 160.0f / sr);
        outHpA = 1.0f - std::exp (-6.283185307179586f * 110.0f / sr);
        inHpZ = 0; outHpZ[0] = outHpZ[1] = 0;
    }
    void reset() { for (auto& x : s) x.reset(); inHpZ = 0; outHpZ[0] = outHpZ[1] = 0; }

    // decay: 0.2 .. 0.85 (la manopola DECAY), mix 0..1
    void process (float* L, float* R, int n, float decay, float mix)
    {
        const float t = std::min (1.0f, std::max (0.0f, (decay - 0.2f) / 0.65f));
        const float g = (model == 1 ? 0.66f : 0.64f) + t * (model == 1 ? 0.29f : 0.31f);
        // code lunghe = più energia: compenso in parte, così la manopola MIX resta coerente
        const float wet = mix * wetGain * std::pow (1.0f - g * g, 0.3f);
        for (int i = 0; i < n; ++i)
        {
            float in = 0.5f * (L[i] + R[i]);
            inHpZ += inHpA * (in - inHpZ); in -= inHpZ;                 // i bassi non entrano nella molla
            in = std::tanh (in * 1.3f) * (1.0f / 1.3f);                 // trasformatore d'ingresso
            float l = 0, r = 0;
            for (auto& sp : s) { const float y = sp.process (in, g); l += y * sp.panL; r += y * sp.panR; }
            outHpZ[0] += outHpA * (l - outHpZ[0]); l -= outHpZ[0];
            outHpZ[1] += outHpA * (r - outHpZ[1]); r -= outHpZ[1];
            L[i] += l * wet; R[i] += r * wet;
        }
    }
    float wetGain = 1.7f;      // stesso volume percepito della molla MK1 con la manopola MIX uguale
};
} // namespace dub
