// Rend l'interface dans un PNG (sans ecran) apres avoir fait passer des coups synthetiques.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <random>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    HitLevelerAudioProcessor proc;
    const double sr = 48000.0;
    proc.prepareToPlay (sr, 512);

    const float levelsDb[] = { -20, -9, -14, -6, -18, -11, -24, -8 };
    std::mt19937 rng (3);
    std::normal_distribution<float> nd (0.0f, 1.0f);

    const int total = (int) (5.0 * sr);
    const int spacing = (int) (0.25 * sr);
    std::vector<float> sig ((size_t) total, 0.0f);
    int hit = 0;
    for (int start = (int) (0.1 * sr); start + (int) (0.2 * sr) < total; start += spacing, ++hit)
    {
        const float amp = std::pow (10.0f, levelsDb[hit % 8] / 20.0f);
        float mx = 0; std::vector<float> b ((size_t) (0.2 * sr));
        for (size_t i = 0; i < b.size(); ++i)
        {
            const float t = (float) i / (float) sr;
            b[i] = std::exp (-t / 0.04f) * (0.7f * std::sin (6.2831853f * 190.0f * t) + 0.25f * nd (rng));
            mx = std::max (mx, std::fabs (b[i]));
        }
        for (size_t i = 0; i < b.size(); ++i) sig[(size_t) start + i] += b[i] / mx * amp;
    }
    // un ghost note sous le seuil
    for (int i = 0; i < 3000; ++i) sig[(size_t) (0.6 * sr) + (size_t) i] += 0.008f * std::exp (-(float) i / 700.0f) * std::sin (0.026f * (float) i);

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, 512);
    for (int pos = 0; pos < total; pos += 512)
    {
        const int n = std::min (512, total - pos);
        buf.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i) { buf.setSample (0, i, sig[(size_t) (pos + i)]); buf.setSample (1, i, sig[(size_t) (pos + i)]); }
        proc.processBlock (buf, midi);
    }

    // 4e argument facultatif : "hidden" pour replier les potards
    if (argc > 4 && juce::String (argv[4]) == "hidden") proc.controlsVisible = false;
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    const int sw = argc > 2 ? std::atoi (argv[2]) : 1120, sh = argc > 3 ? std::atoi (argv[3]) : 700;
    ed->setBounds (0, 0, sw, sh);
    if (argc > 5 && juce::String (argv[5]) == "about") if (auto* e = dynamic_cast<HitLevelerAudioProcessorEditor*> (ed.get())) e->showAbout();
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File f (argc > 1 ? argv[1] : "/tmp/hl_ui.png");
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, os);
    std::printf ("snapshot: %s (%dx%d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    return 0;
}
