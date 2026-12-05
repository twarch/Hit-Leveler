// Banc de test : coups synthetiques de niveaux differents.
#include "../Source/HitLevelerDSP.h"
#include <cstdio>
#include <random>

static float peakDb (const std::vector<float>& v, int a, int b)
{
    float m = 0; for (int i = a; i < b && i < (int) v.size(); ++i) m = std::max (m, std::fabs (v[i]));
    return 20.0f * std::log10 (std::max (m, 1e-9f));
}

int main()
{
    const double sr = 48000.0;
    const int hitSpacing = (int) (0.5 * sr);
    const float levelsDb[] = { -20, -9, -14, -6, -18, -11, -24, -8 };   // niveaux de peak voulus
    const int nHits = 8;
    const int total = hitSpacing * (nHits + 1);

    std::vector<float> in (total, 0.0f);
    std::mt19937 rng (1);
    std::normal_distribution<float> nd (0.0f, 1.0f);

    for (int h = 0; h < nHits; ++h)
    {
        const int start = hitSpacing / 2 + h * hitSpacing;
        const float amp = std::pow (10.0f, levelsDb[h] / 20.0f);
        float mx = 0;
        std::vector<float> burst (int (0.25 * sr));
        for (int i = 0; i < (int) burst.size(); ++i)
        {
            const float t = (float) i / (float) sr;
            const float env = std::exp (-t / 0.05f);
            burst[i] = env * (0.7f * std::sin (6.2831853f * 200.0f * t) + 0.3f * nd (rng));
            mx = std::max (mx, std::fabs (burst[i]));
        }
        for (int i = 0; i < (int) burst.size(); ++i)
            in[start + i] += burst[i] / mx * amp;
    }

    hl::Params p;
    p.targetDb = -10.0f; p.amountPct = 100.0f; p.minDb = -30.0f; p.maxDb = 0.0f;
    p.maxBoostDb = 12.0f; p.maxCutDb = 12.0f;
    hl::HitLevelerDSP dsp;
    dsp.prepare (sr);
    dsp.setParams (p);
    const int lat = dsp.getLatencySamples();

    std::vector<float> out = in;
    const int block = 512;
    for (int i = 0; i < total; i += block)
    {
        const int n = std::min (block, total - i);
        dsp.process (out.data() + i, nullptr, n);
    }

    std::printf ("Latence : %d samples (%.1f ms)\n", lat, 1000.0 * lat / sr);
    std::printf ("Cible : %.1f dB, fenetre min %.1f dB\n\n", p.targetDb, p.minDb);
    std::printf (" hit | in peak(fenetre) | out peak(fenetre) | attendu | ecart | pic total in/out\n");
    float worst = 0;
    const int winS = (int) (0.010 * sr);   // fenetre de mesure de l'algo (~8 ms) + marge
    for (int h = 0; h < nHits; ++h)
    {
        const int start = hitSpacing / 2 + h * hitSpacing;
        const float pi = peakDb (in, start, start + winS);
        const float po = peakDb (out, start + lat, start + lat + winS);
        const float piAll = peakDb (in, start, start + int (0.3 * sr));
        const float poAll = peakDb (out, start + lat, start + lat + int (0.3 * sr));
        const bool inWindow = pi >= p.minDb && pi <= p.maxDb;
        float wantG = p.targetDb - pi;
        wantG = std::min (wantG, p.maxBoostDb);
        wantG = std::max (wantG, -p.maxCutDb);
        const float expected = inWindow ? pi + wantG : pi;
        const float err = po - expected;
        std::printf ("  %d  |   %6.1f        |    %6.1f        | %6.1f  | %+5.2f | %6.1f / %6.1f\n", h, pi, po, expected, err, piAll, poAll);
        if (std::fabs (err) > worst) worst = std::fabs (err);
    }
    std::printf ("\nPire ecart vs attendu (gain clampe par Max boost/cut inclus) : %.2f dB\n", worst);

    // Test 2 : un coup sous le seuil min (ghost note) ne doit pas bouger
    std::vector<float> g (int (sr), 0.0f);
    for (int i = 0; i < 6000; ++i) g[2000 + i] = 0.01f * std::exp (-(float) i / 1500.0f) * std::sin (6.2831853f * 200.0f * i / (float) sr);
    std::vector<float> g2 = g;
    dsp.reset();
    for (int i = 0; i < (int) g2.size(); i += block)
        dsp.process (g2.data() + i, nullptr, std::min (block, (int) g2.size() - i));
    const float gi = peakDb (g, 0, (int) g.size());
    const float go = peakDb (g2, 0, (int) g2.size());
    std::printf ("Ghost note : in %.2f dB, out %.2f dB (doit etre identique)\n", gi, go);

    const bool ok = worst < 1.0f && std::fabs (gi - go) < 0.1f;
    std::printf ("\n%s\n", ok ? "TEST OK" : "TEST ECHEC");
    return ok ? 0 : 1;
}
