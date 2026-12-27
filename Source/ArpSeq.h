#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <functional>
#include <map>
#include <set>

// Arpegiador y secuenciador al estilo Bree6 Keyboard. Comparten reloj y division.
struct ArpSeq : juce::HighResolutionTimer
{
    struct Note { int note, vel; bool tied; };
    using Step = std::vector<Note>;
    static constexpr int maxNotes = 400;

    juce::CriticalSection lock;
    std::function<void (int, int)> emit;                    // nota, velocidad (0 = note off)

    bool arpOn = false, hold = false, triplet = false, ext = false, dawSync = false;
    int pattern = 0, range = 1, division = 2, multi = 1;    // division: 1/4 1/8 1/16 1/32
    double bpm = 120.0;

    std::vector<Step> steps;
    bool playing = false, recording = false, trOnce = false, trLatch = false;
    int transpose = 0, pos = 0;

    // Datos del DAW, escritos desde processBlock
    double hostBpm = 0, hostPpq = 0, hostStamp = 0;
    bool hostPlaying = false;

    ~ArpSeq() override { stopTimer(); }

    void start() { lastMs = now(); startTimer (1); }
    static double now() { return juce::Time::getMillisecondCounterHiRes(); }

    //==========================================================================
    void keyDown (int n, int vel, bool thru = true)
    {
        const juce::ScopedLock sl (lock);
        if (trOnce || trLatch)
        {
            const int first = firstNote();
            if (first >= 0) transpose = n - first;
            trOnce = false;
            return;
        }
        if (recording && ! held.count (n)) pending.push_back ({ n, vel, false });
        if (held.empty() && hold) latched.clear();
        held[n] = vel;
        if (arpOn)
        {
            removeLatched (n);
            latched.push_back ({ n, vel, false });
        }
        else if (thru && ! direct.count (n)) { direct.insert (n); on (n, vel); }
    }

    void keyUp (int n)
    {
        const juce::ScopedLock sl (lock);
        if (recording && isPending (n)) commit();
        held.erase (n);
        if (direct.erase (n)) off (n);
        if (arpOn && ! hold) removeLatched (n);
    }

    void setArp (bool b)
    {
        const juce::ScopedLock sl (lock);
        if (b == arpOn) return;
        arpOn = b;
        if (b)
        {
            for (int n : direct) off (n);
            direct.clear();
            latched.clear();
            for (auto& k : held) latched.push_back ({ k.first, k.second, false });
            restart();
        }
        else
        {
            releaseArp();
            latched.clear();
            for (auto& k : held) { direct.insert (k.first); on (k.first, k.second); }
        }
    }

    void setHold (bool b)
    {
        const juce::ScopedLock sl (lock);
        hold = b;
        if (! b)
            latched.erase (std::remove_if (latched.begin(), latched.end(),
                           [this] (const Note& x) { return ! held.count (x.note); }), latched.end());
    }

    void setRecording (bool b)
    {
        const juce::ScopedLock sl (lock);
        if (b) { setPlaying (false); steps.clear(); transpose = 0; }
        else if (! pending.empty()) commit();
        pending.clear();
        recording = b;
    }

    // Sin teclas apretadas inserta un silencio; con teclas, una ligadura
    void restTie()
    {
        const juce::ScopedLock sl (lock);
        if (! recording || steps.size() >= 1024) return;
        if (! pending.empty()) commit();
        Step s;
        for (auto& k : held) s.push_back ({ k.first, k.second, true });
        steps.push_back (s);
    }

    void setPlaying (bool b)
    {
        const juce::ScopedLock sl (lock);
        if (b && recording) setRecording (false);
        if (b && steps.empty()) return;
        playing = b;
        pos = 0;
        if (b) restart(); else releaseSeq();
    }

    void clear()
    {
        const juce::ScopedLock sl (lock);
        setPlaying (false);
        recording = false;
        pending.clear(); steps.clear();
        transpose = 0;
    }

    void panic()
    {
        const juce::ScopedLock sl (lock);
        playing = false;
        releaseSeq(); releaseArp();
        for (int n : direct) off (n);
        direct.clear(); held.clear(); latched.clear(); pending.clear();
    }

    int noteCount() const
    {
        int c = 0;
        for (auto& s : steps) for (auto& n : s) if (! n.tied) ++c;
        return c;
    }

    //==========================================================================
    // "nota:vel:ligada,...;..." (un paso vacio es un silencio)
    juce::String seqToString() const
    {
        juce::StringArray all;
        for (auto& s : steps)
        {
            juce::StringArray one;
            for (auto& n : s) one.add (juce::String (n.note) + ":" + juce::String (n.vel) + ":" + juce::String ((int) n.tied));
            all.add (one.isEmpty() ? "-" : one.joinIntoString (","));
        }
        return all.joinIntoString (";");
    }

    void seqFromString (const juce::String& text)
    {
        const juce::ScopedLock sl (lock);
        clear();
        for (auto& st : juce::StringArray::fromTokens (text, ";", ""))
        {
            if (st.isEmpty() || steps.size() >= 1024) continue;
            Step s;
            for (auto& nt : juce::StringArray::fromTokens (st, ",", ""))
            {
                auto f = juce::StringArray::fromTokens (nt, ":", "");
                if (f.size() == 3)
                    s.push_back ({ juce::jlimit (0, 127, f[0].getIntValue()),
                                   juce::jlimit (1, 127, f[1].getIntValue()), f[2].getIntValue() != 0 });
            }
            steps.push_back (s);
        }
    }

    juce::String settingsToString() const
    {
        return juce::StringArray { juce::String ((int) arpOn), juce::String ((int) hold), juce::String ((int) triplet),
                                   juce::String ((int) ext), juce::String ((int) dawSync), juce::String (pattern),
                                   juce::String (range), juce::String (division), juce::String (multi),
                                   juce::String (bpm) }.joinIntoString (",");
    }

    void settingsFromString (const juce::String& text)
    {
        auto f = juce::StringArray::fromTokens (text, ",", "");
        if (f.size() < 10) return;
        const juce::ScopedLock sl (lock);
        setArp (f[0].getIntValue() != 0);
        hold = f[1].getIntValue() != 0;
        triplet = f[2].getIntValue() != 0;
        ext = f[3].getIntValue() != 0;
        dawSync = f[4].getIntValue() != 0;
        pattern = juce::jlimit (0, 3, f[5].getIntValue());
        range = juce::jlimit (1, 4, f[6].getIntValue());
        division = juce::jlimit (0, 3, f[7].getIntValue());
        multi = juce::jlimit (1, 3, f[8].getIntValue());
        bpm = juce::jlimit (40.0, 300.0, f[9].getDoubleValue());
    }

    //==========================================================================
    // Avanza el reloj. t en milisegundos (publico para poder probarlo).
    void tick (double t)
    {
        const juce::ScopedLock sl (lock);
        const double len = (1.0 / (1 << division)) * (triplet ? 2.0 / 3.0 : 1.0);    // en negras
        const bool useHost = dawSync && hostBpm > 0;
        const double tempo = useHost ? hostBpm : bpm;
        const double delta = juce::jmax (0.0, t - lastMs) * tempo / 60000.0;
        lastMs = t;

        bool boundary = false;
        double phase = 0;
        if (useHost && hostPlaying && t - hostStamp < 500.0)
        {
            const double ppq = hostPpq + (t - hostStamp) * tempo / 60000.0;
            const auto index = (juce::int64) std::floor (ppq / len + 1.0e-6);
            phase = ppq / len - (double) index;
            boundary = index != lastIndex;
            lastIndex = index;
            beat = phase * len;
        }
        else
        {
            beat += delta;
            if (beat >= len) { beat = std::fmod (beat, len); boundary = true; }
            phase = beat / len;
            lastIndex = -1;
        }
        if (fresh) { boundary = true; fresh = false; beat = 0; phase = 0; }

        if (boundary) { gateClosed = false; step(); }
        else if (! gateClosed && phase >= 0.65) { gateClosed = true; closeGate(); }
    }

    void hiResTimerCallback() override { tick (now()); }

private:
    std::map<int, int> held;                 // nota -> velocidad
    std::vector<Note> latched, pending;      // en orden de pulsacion
    std::set<int> direct, arpSounding, seqSounding;
    int refs[128] = {};
    int arpIndex = 0;
    bool fresh = false, gateClosed = false;
    double beat = 0, lastMs = 0;
    juce::int64 lastIndex = -1;
    juce::Random rng;

    void on (int n, int vel)
    {
        if (n < 0 || n > 127 || ! emit) return;
        if (refs[n]++ > 0) emit (n, 0);
        emit (n, vel);
    }
    void off (int n)
    {
        if (n < 0 || n > 127 || ! emit || refs[n] == 0) return;
        if (--refs[n] == 0) emit (n, 0);
    }

    void restart()
    {
        arpIndex = 0;
        // Si ya hay algo sonando, el nuevo se engancha en el proximo paso
        if (arpSounding.empty() && seqSounding.empty() && ! (dawSync && hostPlaying)) fresh = true;
    }

    bool isPending (int n) const
    {
        for (auto& p : pending) if (p.note == n) return true;
        return false;
    }
    void removeLatched (int n)
    {
        latched.erase (std::remove_if (latched.begin(), latched.end(),
                       [n] (const Note& x) { return x.note == n; }), latched.end());
    }
    void commit()
    {
        if (noteCount() + (int) pending.size() <= maxNotes && steps.size() < 1024)
        {
            Step s = pending;
            for (auto& k : held) if (! isPending (k.first)) s.push_back ({ k.first, k.second, true });
            steps.push_back (s);
        }
        pending.clear();
    }

    int firstNote() const
    {
        for (auto& s : steps) if (! s.empty()) return s.front().note;
        return -1;
    }

    void releaseArp() { for (int n : arpSounding) off (n); arpSounding.clear(); }
    void releaseSeq() { for (int n : seqSounding) off (n); seqSounding.clear(); }

    static bool tiedIn (const Step& s, int n)
    {
        for (auto& x : s) if (x.tied && x.note == n) return true;
        return false;
    }

    void closeGate()
    {
        releaseArp();
        if (! playing || steps.empty()) return;
        const auto& next = steps[(size_t) pos % steps.size()];
        for (auto it = seqSounding.begin(); it != seqSounding.end();)
        {
            if (tiedIn (next, *it - transpose)) ++it;
            else { off (*it); it = seqSounding.erase (it); }
        }
    }

    void step()
    {
        releaseArp();
        if (playing && ! steps.empty())
        {
            const Step s = steps[(size_t) pos % steps.size()];
            pos = (int) (((size_t) pos + 1) % steps.size());
            std::set<int> keep;
            for (auto& n : s) if (n.tied && seqSounding.count (n.note + transpose)) keep.insert (n.note + transpose);
            for (int n : seqSounding) if (! keep.count (n)) off (n);
            seqSounding = keep;
            for (auto& n : s)
            {
                const int m = n.note + transpose;
                if (m >= 0 && m <= 127 && ! seqSounding.count (m)) { seqSounding.insert (m); on (m, n.vel); }
            }
        }

        if (! arpOn || latched.empty()) { arpIndex = 0; return; }

        auto base = latched;
        std::sort (base.begin(), base.end(), [] (const Note& a, const Note& b) { return a.note < b.note; });
        std::vector<Note> seq;
        for (int o = 0; o < range; ++o)
            for (auto n : base) if (n.note + 12 * o <= 127) seq.push_back ({ n.note + 12 * o, n.vel, false });

        const int size = (int) seq.size();
        if (pattern == 1) std::reverse (seq.begin(), seq.end());
        if (pattern == 2) for (int i = size - 2; i > 0; --i) seq.push_back (seq[(size_t) i]);

        const int total = (int) seq.size();
        const int start = pattern == 3 ? rng.nextInt (total) : arpIndex % total;
        arpIndex = (arpIndex + 1) % total;
        for (int k = 0; k < juce::jmin (multi, total); ++k)
        {
            const auto& n = seq[(size_t) ((start + k) % total)];
            if (arpSounding.insert (n.note).second) on (n.note, n.vel);
        }
    }
};

//==============================================================================
struct ArpSeqPanel : juce::Component, juce::Timer
{
    ArpSeq& e;
    juce::TextButton arp { "Arp" }, hold { "Hold" }, trip { "Tresillo" }, dbl { "Doble" }, tpl { "Triple" }, ext { "MIDI ext" },
                     rec { "Grabar" }, play { "Play" }, rest { "Silencio / Ligar" }, trans { "Transponer" }, wipe { "Borrar" },
                     load { "Cargar" }, save { "Guardar" };
    juce::ComboBox pattern, range, division, sync, bank, slot;
    juce::Slider tempo { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::TextEditor name;
    juce::Label info;

    ArpSeqPanel (ArpSeq& engine) : e (engine)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &arp, &hold, &trip, &dbl, &tpl, &ext, &rec, &play, &rest, &trans,
                        &wipe, &load, &save, &pattern, &range, &division, &sync, &bank, &slot, &tempo, &name, &info })
            addAndMakeVisible (c);

        pattern.addItemList ({ "Up", "Down", "Up/Down", "Random" }, 1);
        range.addItemList ({ "1 octava", "2 octavas", "3 octavas", "4 octavas" }, 1);
        division.addItemList ({ "1/4", "1/8", "1/16", "1/32" }, 1);
        sync.addItemList ({ "Interno", "DAW" }, 1);
        for (int i = 1; i <= 8; ++i) { bank.addItem ("Banco " + juce::String (i), i); slot.addItem ("Slot " + juce::String (i), i); }
        bank.setSelectedId (1); slot.setSelectedId (1);
        tempo.setRange (40, 300, 1);
        tempo.setTextValueSuffix (" BPM");
        tempo.setTextBoxStyle (juce::Slider::TextBoxRight, false, 66, 20);
        name.setTextToShowWhenEmpty ("Nombre de la secuencia", juce::Colour (0xff7d8a96));
        trans.setTooltip ("La proxima nota transpone. Shift + clic lo deja fijo.");

        arp.onClick      = [this] { e.setArp (! e.arpOn); };
        hold.onClick     = [this] { e.setHold (! e.hold); };
        trip.onClick     = [this] { const juce::ScopedLock sl (e.lock); e.triplet = ! e.triplet; };
        dbl.onClick      = [this] { const juce::ScopedLock sl (e.lock); e.multi = e.multi == 2 ? 1 : 2; };
        tpl.onClick      = [this] { const juce::ScopedLock sl (e.lock); e.multi = e.multi == 3 ? 1 : 3; };
        ext.onClick      = [this] { const juce::ScopedLock sl (e.lock); e.ext = ! e.ext; };
        pattern.onChange = [this] { const juce::ScopedLock sl (e.lock); e.pattern = pattern.getSelectedId() - 1; };
        range.onChange   = [this] { const juce::ScopedLock sl (e.lock); e.range = range.getSelectedId(); };
        division.onChange= [this] { const juce::ScopedLock sl (e.lock); e.division = division.getSelectedId() - 1; };
        sync.onChange    = [this] { const juce::ScopedLock sl (e.lock); e.dawSync = sync.getSelectedId() == 2; };
        tempo.onValueChange = [this] { const juce::ScopedLock sl (e.lock); e.bpm = tempo.getValue(); };
        rec.onClick      = [this] { e.setRecording (! e.recording); };
        play.onClick     = [this] { e.setPlaying (! e.playing); };
        rest.onClick     = [this] { e.restTie(); };
        trans.onClick    = [this]
        {
            const juce::ScopedLock sl (e.lock);
            const bool active = e.trOnce || e.trLatch;
            const bool shift = juce::ModifierKeys::currentModifiers.isShiftDown();
            e.trLatch = ! active && shift;
            e.trOnce = ! active && ! shift;
        };
        wipe.onClick = [this] { e.clear(); };
        bank.onChange = slot.onChange = [this] { name.setText (stored().upToFirstOccurrenceOf ("|", false, false), false); };
        save.onClick = [this]
        {
            auto lines = readFile();
            const juce::ScopedLock sl (e.lock);
            lines.set (index(), name.getText().removeCharacters ("|\r\n") + "|" + e.seqToString());
            file().getParentDirectory().createDirectory();
            if (! file().replaceWithText (lines.joinIntoString ("\n")))
                info.setText ("No se pudo guardar", juce::dontSendNotification);
        };
        load.onClick = [this]
        {
            const auto s = stored();
            if (s.contains ("|")) e.seqFromString (s.fromFirstOccurrenceOf ("|", false, false));
        };
        bank.onChange();
        setSize (1152, 156);
        startTimerHz (20);
    }

    static juce::File file()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Bree6Panel").getChildFile ("secuencias.txt");
    }
    static juce::StringArray readFile()
    {
        juce::StringArray l;
        file().readLines (l);
        while (l.size() < 64) l.add ({});
        return l;
    }
    int index() const { return (bank.getSelectedId() - 1) * 8 + slot.getSelectedId() - 1; }
    juce::String stored() const { return readFile()[index()]; }

    void resized() override
    {
        arp.setBounds (12, 34, 70, 26);   hold.setBounds (86, 34, 70, 26);
        pattern.setBounds (164, 34, 110, 26); range.setBounds (280, 34, 110, 26); division.setBounds (396, 34, 72, 26);
        trip.setBounds (12, 68, 70, 26);  dbl.setBounds (86, 68, 70, 26);  tpl.setBounds (164, 68, 70, 26);
        ext.setBounds (242, 68, 80, 26);  sync.setBounds (330, 68, 90, 26);
        tempo.setBounds (8, 104, 460, 26);

        rec.setBounds (596, 34, 70, 26);  play.setBounds (670, 34, 60, 26); rest.setBounds (734, 34, 120, 26);
        trans.setBounds (858, 34, 96, 26); wipe.setBounds (958, 34, 64, 26);
        info.setBounds (1028, 34, 120, 26);
        bank.setBounds (596, 118, 90, 26); slot.setBounds (690, 118, 76, 26); name.setBounds (772, 118, 220, 26);
        load.setBounds (998, 118, 72, 26); save.setBounds (1074, 118, 72, 26);
    }

    void paint (juce::Graphics& g) override
    {
        for (auto card : { juce::Rectangle<int> (0, 0, 576, 156), juce::Rectangle<int> (584, 0, 568, 156) })
        {
            g.setColour (juce::Colour (0xff26313c)); g.fillRoundedRectangle (card.toFloat(), 8.0f);
            g.setColour (juce::Colour (0xff384654)); g.drawRoundedRectangle (card.toFloat(), 8.0f, 1.0f);
            g.setColour (juce::Colour (0xffe89935)); g.setFont (juce::Font (14.0f, juce::Font::bold));
            g.drawText (card.getX() == 0 ? "Arpegiador" : "Secuenciador", card.getX() + 12, 8, 200, 18,
                        juce::Justification::centredLeft);
        }

        // Vista tipo piano roll de la secuencia
        const juce::Rectangle<float> roll (596.0f, 66.0f, 550.0f, 46.0f);
        g.setColour (juce::Colour (0xff14191f)); g.fillRect (roll);
        const juce::ScopedLock sl (e.lock);
        if (e.steps.empty()) return;
        int lo = 127, hi = 0;
        for (auto& s : e.steps) for (auto& n : s) { lo = juce::jmin (lo, n.note); hi = juce::jmax (hi, n.note); }
        const float w = roll.getWidth() / (float) juce::jmax (16, (int) e.steps.size());
        const float h = (roll.getHeight() - 4.0f) / (float) juce::jmax (1, hi - lo + 1);
        if (e.playing)
        {
            const int current = (e.pos + (int) e.steps.size() - 1) % (int) e.steps.size();
            g.setColour (juce::Colour (0x33ffffff)); g.fillRect (roll.getX() + w * (float) current, roll.getY(), w, roll.getHeight());
        }
        g.setColour (juce::Colour (0xffe89935));
        for (size_t i = 0; i < e.steps.size(); ++i)
            for (auto& n : e.steps[i])
                g.fillRect (roll.getX() + w * (float) i - (n.tied ? 1.0f : 0.0f), roll.getBottom() - 2.0f - h * (float) (n.note - lo + 1),
                            juce::jmax (1.0f, w - (n.tied ? 0.0f : 1.0f)), juce::jmax (1.0f, h));
    }

    void timerCallback() override
    {
        {
            const juce::ScopedLock sl (e.lock);
            auto t = [] (juce::TextButton& b, bool v) { b.setToggleState (v, juce::dontSendNotification); };
            t (arp, e.arpOn); t (hold, e.hold); t (trip, e.triplet); t (dbl, e.multi == 2); t (tpl, e.multi == 3);
            t (ext, e.ext); t (rec, e.recording); t (play, e.playing); t (trans, e.trOnce || e.trLatch);
            pattern.setSelectedId (e.pattern + 1, juce::dontSendNotification);
            range.setSelectedId (e.range, juce::dontSendNotification);
            division.setSelectedId (e.division + 1, juce::dontSendNotification);
            sync.setSelectedId (e.dawSync ? 2 : 1, juce::dontSendNotification);
            if (! tempo.isMouseButtonDown())
                tempo.setValue (e.dawSync && e.hostBpm > 0 ? e.hostBpm : e.bpm, juce::dontSendNotification);
            tempo.setEnabled (! (e.dawSync && e.hostBpm > 0));
            info.setText (juce::String (e.noteCount()) + "/400  T " + juce::String (e.transpose), juce::dontSendNotification);
        }
        repaint();
    }
};
