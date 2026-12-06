#pragma once
// Coeur DSP du Hit Leveler, sans dependance a JUCE (testable seul).
// Port fidele du JSFX : detection de coup, mesure du peak sur une courte
// fenetre grace au lookahead, gain constant applique sur tout le coup.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace hl
{
struct Params
{
    float targetDb    = -12.0f;
    float amountPct   = 100.0f;
    float minDb       = -35.0f;
    float maxDb       = 0.0f;
    float maxBoostDb  = 12.0f;
    float maxCutDb    = 12.0f;
    float detectHpHz  = 20.0f;
    float detectLpHz  = 20000.0f;
    float attackMs    = 0.5f;
    float releaseMs   = 60.0f;
    float lookaheadMs = 15.0f;
    float windowMs    = 8.0f;
    float holdMs      = 250.0f;
    float retrigDb    = 5.0f;
};

class HitLevelerDSP
{
public:
    static constexpr int N = 16384;      // puissance de 2
    static constexpr int MASK = N - 1;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        bufL.assign (N, 0.0f);
        bufR.assign (N, 0.0f);
        dbuf.assign (N, 0.0f);
        xbuf.assign (N, 0.0f);
        gbuf.assign (N, 1.0f);
        reset();
        setParams (p);
    }

    void reset()
    {
        wp = 0; state = 0; armed = true; curG = 1.0f; gs = 1.0f; env = 0.0f;
        lp1 = lp2 = hl1 = hl2 = 0.0f;
        mc = hc = 0; pk = 0.0f;
        tick = 0; lastHitTick = -1000000000LL; trigTick = 0; trigFromDecay = false;
        lastPeakDb = -99.0f; lastGainDb = 0.0f;
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        std::fill (dbuf.begin(), dbuf.end(), 0.0f);
        std::fill (xbuf.begin(), xbuf.end(), 0.0f);
        hitCount = ignoreCount = 0;
        std::fill (gbuf.begin(), gbuf.end(), 1.0f);
    }

    void setParams (const Params& np)
    {
        p = np;
        const double twoPi = 6.283185307179586;
        amt     = p.amountPct / 100.0f;
        thrMin  = std::pow (10.0f, p.minDb / 20.0f);
        thrMax  = std::pow (10.0f, p.maxDb / 20.0f);
        endThr  = thrMin * 0.5f;
        ahp     = 1.0f - (float) std::exp (-twoPi * p.detectHpHz / sr);
        alp     = 1.0f - (float) std::exp (-twoPi * p.detectLpHz / sr);
        useLp   = p.detectLpHz < 19999.0f;   // filtres desactives en position ouverte, sinon la mesure
        useHp   = p.detectHpHz > 20.0f;      // du peak serait biaisee par les filtres
        ca      = (float) std::exp (-1.0 / (sr * p.attackMs * 0.001));
        cr      = (float) std::exp (-1.0 / (sr * p.releaseMs * 0.001));
        envRel  = (float) std::exp (-1.0 / (sr * 0.010));
        retr    = std::pow (10.0f, p.retrigDb / 20.0f);
        onsetR  = std::pow (10.0f, onsetDb / 20.0f);
        onsetRClose = std::pow (10.0f, onsetCloseDb / 20.0f);
        preS    = (int) std::floor (0.015 * sr);   // fenetre "avant" le coup : de -15 ms ...
        gapS    = (int) std::floor (0.005 * sr);   // ... a -5 ms (on exclut le debut de l'attaque elle-meme)
        closeS  = (long long) std::floor (0.200 * sr);
        hMax    = (int) std::floor (p.holdMs * 0.001 * sr);

        prs = (int) std::floor ((2.0 + 3.0 * p.attackMs) * 0.001 * sr);
        Ls  = (int) std::floor (p.lookaheadMs * 0.001 * sr);
        if (Ls < prs + 2) Ls = prs + 2;
        if (Ls > N - 2)   Ls = N - 2;
        pwS = (int) std::floor (p.windowMs * 0.001 * sr);
        if (pwS > Ls - prs - 1) pwS = Ls - prs - 1;
        if (pwS < 1) pwS = 1;
    }

    void setBypass (bool b) { bypassed = b; }
    void setListen (bool b) { listen = b; }      // sortie = signal de detection filtre (pour regler HP/LP a l'oreille)
    int getLatencySamples() const { return Ls; }
    float getLastPeakDb() const   { return lastPeakDb; }
    float getLastGainDb() const   { return lastGainDb; }
    float getCurrentGain() const  { return gs; }

    // Valeurs alignees sur la sortie, utiles pour le scope de l'interface
    float getScopeIn() const  { return scopeIn; }
    float getScopeOut() const { return scopeOut; }
    // Version signee (alignee sur la sortie) : crete positive et negative du signal de detection
    float getScopeInPos() const  { return scopeInP; }
    float getScopeInNeg() const  { return scopeInN; }
    float getScopeOutPos() const { return scopeOutP; }
    float getScopeOutNeg() const { return scopeOutN; }
    // Compteurs d'evenements, pour marquer les coups dans le scope
    unsigned getHitCount() const    { return hitCount; }      // coups traites
    unsigned getIgnoredCount() const { return ignoreCount; }  // coups vus mais laisses tels quels (fausse attaque, au-dessus de Max)

    void process (float* left, float* right, int numSamples)
    {
        for (int s = 0; s < numSamples; ++s)
        {
            const float l = left[s];
            const float r = right != nullptr ? right[s] : l;

            bufL[wp] = l;
            bufR[wp] = r;

            // signal de detection : mono, filtre passe-bas puis passe-haut (2 poles)
            float x = (l + r) * 0.5f;
            if (useLp)
            {
                lp1 += alp * (x - lp1);
                lp2 += alp * (lp1 - lp2);
                x = lp2;
            }
            if (useHp)
            {
                hl1 += ahp * (x - hl1);
                const float y1 = x - hl1;
                hl2 += ahp * (y1 - hl2);
                x = y1 - hl2;
            }
            xbuf[wp] = x;
            const float d = std::fabs (x);
            dbuf[wp] = d;

            const float envPrev = env;
            env = std::max (d, env * envRel);

            if (state != 1 && env < endThr)
                armed = true;

            bool trig = false;
            if (state != 1 && d > thrMin && (armed || d > envPrev * retr))
            {
                trig = true;
                trigFromDecay = (state == 2);
                trigPos = wp;
                trigTick = tick;
                state = 1;
                armed = false;
                mc = 0;
                pk = d;
            }

            if (state == 1 && ! trig)
            {
                pk = std::max (pk, d);
                ++mc;
            }

            if (state == 1 && mc >= pwS)
            {
                // Un vrai coup monte nettement par rapport a ce qui precede. Une remontee de la
                // queue d'un coup precedent (rebond, resonance) n'est pas un nouveau coup : on la laisse telle quelle.
                bool sharpOnset = true;
                if (! trigFromDecay)
                {
                    float before = 0.0f;
                    for (int i = gapS; i <= preS; ++i)
                        before = std::max (before, dbuf[(trigPos - i + N) & MASK]);
                    const bool close = (trigTick - lastHitTick) < closeS;   // juste apres un autre coup : exigence plus forte
                    sharpOnset = pk >= before * (close ? onsetRClose : onsetR);
                }

                if (! sharpOnset)
                {
                    state = 0;          // gain inchange (1.0), desarme jusqu'au prochain silence
                    ++ignoreCount;
                }
                else
                {
                    const float pkDb = 20.0f * std::log10 (pk);
                    const bool within = (pk >= thrMin && pk <= thrMax);
                    float gdb = within ? (p.targetDb - pkDb) * amt : 0.0f;
                    gdb = std::min (gdb, p.maxBoostDb);
                    gdb = std::max (gdb, -p.maxCutDb);
                    curG = std::pow (10.0f, gdb / 20.0f);

                    for (int i = 0; i < mc + prs + 1; ++i)
                        gbuf[(wp - mc - prs + i + N) & MASK] = curG;

                    lastHitTick = trigTick;
                    if (within) ++hitCount; else ++ignoreCount;
                    lastPeakDb = pkDb;
                    lastGainDb = gdb;
                    state = 2;
                    hc = 0;
                }
            }

            if (state == 2)
            {
                ++hc;
                if (env < endThr || hc > hMax)
                {
                    state = 0;
                    curG = 1.0f;
                }
            }

            gbuf[wp] = curG;

            const int rp = (wp - Ls + N) & MASK;
            const float tg = bypassed ? 1.0f : gbuf[rp];
            const float coef = (tg == 1.0f) ? cr : ca;
            gs = tg + (gs - tg) * coef;

            const float xr = xbuf[rp];
            if (listen)
            {
                left[s] = xr;
                if (right != nullptr)
                    right[s] = xr;
            }
            else
            {
                left[s] = bufL[rp] * gs;
                if (right != nullptr)
                    right[s] = bufR[rp] * gs;
            }

            scopeIn  = dbuf[rp];
            scopeOut = dbuf[rp] * gs;
            scopeInP  = std::max (xr, 0.0f);
            scopeInN  = std::max (-xr, 0.0f);
            scopeOutP = scopeInP * gs;
            scopeOutN = scopeInN * gs;

            wp = (wp + 1) & MASK;
            ++tick;
        }
    }

private:
    Params p;
    double sr = 44100.0;

    std::vector<float> bufL, bufR, dbuf, xbuf, gbuf;
    int wp = 0, state = 0, mc = 0, hc = 0;
    bool armed = true;
    float curG = 1.0f, gs = 1.0f, env = 0.0f, pk = 0.0f;
    float lp1 = 0, lp2 = 0, hl1 = 0, hl2 = 0;
    float lastPeakDb = -99.0f, lastGainDb = 0.0f;
    float scopeIn = 0.0f, scopeOut = 0.0f, scopeInP = 0.0f, scopeInN = 0.0f, scopeOutP = 0.0f, scopeOutN = 0.0f;
    unsigned hitCount = 0, ignoreCount = 0;
    bool listen = false;

    float amt = 1, thrMin = 0, thrMax = 1, endThr = 0, ahp = 0, alp = 1;
    float ca = 0, cr = 0, envRel = 0, retr = 1;
    int hMax = 0, prs = 0, Ls = 0, pwS = 1;
    bool useLp = false, useHp = false, bypassed = false, trigFromDecay = false;
    int trigPos = 0, preS = 0, gapS = 0;
    long long tick = 0, lastHitTick = -1000000000LL, trigTick = 0, closeS = 0;
    // Une remontee de la queue d'un coup n'est pas un nouveau coup : un vrai coup monte d'au moins
    // 8 dB (14 dB dans les 200 ms qui suivent un autre coup) par rapport au niveau qui le precede.
    float onsetDb = 8.0f, onsetCloseDb = 14.0f, onsetR = 2.5f, onsetRClose = 5.0f;
};
} // namespace hl
