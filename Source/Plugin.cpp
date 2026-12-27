#include <juce_audio_utils/juce_audio_utils.h>
#include <map>
#include <set>
#include "ArpSeq.h"
using namespace juce;

struct Def { int cc; const char* name; int sec, lo, hi, init; const char* opts; int vals[7]; };
static const char* secs[] = {
    "Oscilador", "Filtro", "Amplificador", "LFO",
    "Envolvente 1", "Envolvente 2", "Voces", "Efectos"
};
static const Def defs[] = {
    // 0: Oscilador
    {14,"Onda",0,0,127,16,"Saw|Pulse|Saw+Pulse|Sub|Saw+Sub|Pulse+Sub|Saw+Pulse+Sub",{16,32,48,64,80,96,112}},
    {15,"PW",0,0,127,64},
    {22,"LFO pitch",0,0,127,0},
    {26,"LFO PWM",0,0,127,0},
    {39,"Rueda LFO",0,0,127,0},
    {42,"AT LFO",0,0,127,0},

    // 1: Filtro
    {74,"Cutoff",1,0,127,127},
    {71,"Resonance",1,0,127,0},
    {89,"Env 1",1,0,127,0},
    {90,"LFO",1,0,127,0},
    {85,"Keyboard",1,0,127,0},
    {86,"Velocity",1,0,127,0},
    {87,"Aftertouch",1,0,127,0},
    {88,"Mod wheel",1,0,127,0},

    // 2: Amplificador
    {103,"LFO amp",2,0,127,0},
    {93,"Key amp",2,0,127,0},
    {94,"Velocity amp",2,0,127,0},
    {41,"Nivel",2,0,127,100},
    {7,"Volumen",2,0,127,100},

    // 3: LFO
    {53,"Forma",3,0,127,0,"Triangle|Ramp up|Ramp down|Square|Noise / S&H",{0,16,32,48,64}},
    {76,"Rate",3,0,127,64},

    // 4: Envolvente 1
    {16,"Attack",4,0,127,0},
    {17,"Decay",4,0,127,64},
    {18,"Sustain",4,0,127,100},
    {19,"Release",4,0,127,20},

    // 5: Envolvente 2
    {80,"Attack",5,0,127,0},
    {81,"Decay",5,0,127,64},
    {82,"Sustain",5,0,127,127},
    {83,"Release",5,0,127,20},

    // 6: Voces
    {36,"Modo voz",6,0,127,0,"Poly stereo|Poly|Mono|Unison",{0,32,64,96}},
    {37,"Detune",6,0,127,64},
    {5,"Glide",6,0,127,0},
    {35,"Intervalo",6,52,76,64},
    {43,"Transpose",6,16,112,64},
    {40,"Bend range",6,0,127,0},

    // 7: Efectos
    {13,"Chorus",7,0,127,0},
    {111,"Delay time",7,0,127,40},
    {112,"Feedback",7,0,127,30},
    {12,"Delay mix",7,0,127,0}
};
constexpr int N = (int) numElementsInArray(defs);

struct Bree6LookAndFeel : LookAndFeel_V4 {
    Bree6LookAndFeel() {
        setColour(ResizableWindow::backgroundColourId, Colour(0xff1e242b));
        setColour(ComboBox::backgroundColourId, Colour(0xff182028));
        setColour(ComboBox::outlineColourId, Colour(0xff4a5866));
        setColour(ComboBox::textColourId, Colour(0xffe6edf3));
        setColour(ComboBox::arrowColourId, Colour(0xffe6edf3));
        setColour(TextButton::buttonColourId, Colour(0xff2a343f));
        setColour(TextButton::buttonOnColourId, Colour(0xffd98a2b));
        setColour(TextButton::textColourOffId, Colour(0xffe6edf3));
        setColour(TextButton::textColourOnId, Colour(0xff11161b));
        setColour(TextEditor::backgroundColourId, Colour(0xff182028));
        setColour(TextEditor::outlineColourId, Colour(0xff4a5866));
        setColour(TextEditor::textColourId, Colour(0xffe6edf3));
        setColour(Label::textColourId, Colour(0xffd4dde6));
        setColour(Slider::rotarySliderFillColourId, Colour(0xffe89935));
        setColour(Slider::rotarySliderOutlineColourId, Colour(0xff3c4854));
        setColour(Slider::thumbColourId, Colour(0xffe89935));
        setColour(Slider::textBoxTextColourId, Colour(0xffd4dde6));
        setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour(Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    }

    void drawRotarySlider(Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle, Slider&) override {
        auto bounds = Rectangle<int>(x, y, width, height).toFloat().reduced(4.0f);
        auto radius = jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        auto cx = bounds.getCentreX();
        auto cy = bounds.getCentreY();
        auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        Path bgArc;
        bgArc.addCentredArc(cx, cy, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(Colour(0xff3c4854));
        g.strokePath(bgArc, PathStrokeType(3.0f, PathStrokeType::curved, PathStrokeType::rounded));

        if (sliderPos > 0.001f) {
            Path valArc;
            valArc.addCentredArc(cx, cy, radius, radius, 0.0f, rotaryStartAngle, angle, true);
            g.setColour(Colour(0xffe89935));
            g.strokePath(valArc, PathStrokeType(3.0f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        float bodyR = radius * 0.78f;
        g.setColour(Colour(0xff14191f));
        g.fillEllipse(cx - bodyR, cy - bodyR, bodyR * 2.0f, bodyR * 2.0f);
        g.setColour(Colour(0xff2c3640));
        g.drawEllipse(cx - bodyR, cy - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

        Path p;
        p.addRectangle(-1.2f, -bodyR + 2.0f, 2.4f, bodyR * 0.72f);
        g.setColour(Colour(0xffeef3f7));
        g.fillPath(p, AffineTransform::rotation(angle).translated(cx, cy));
    }
};

struct PatchData {
    bool saved = false;
    String name;
    float norm[N] = {};
};

struct Proc : AudioProcessor, Timer, MidiInputCallback {
    RangedAudioParameter* par[N];
    std::atomic<int> last[N];
    std::atomic<int> bankMsb { 0 }, bankLsb { 0 }, program { 0 };
    String inId, outId, patchName { "Preset 1" };
    int channel = 1;
    std::unique_ptr<MidiInput> in;
    std::unique_ptr<MidiOutput> out;

    // Memoria de presets por clave "msb_lsb_prog"
    std::map<String, PatchData> bankMem;
    CriticalSection memLock, outLock;
    ArpSeq engine;

    Proc() : AudioProcessor(BusesProperties().withInput("In", AudioChannelSet::stereo()).withOutput("Out", AudioChannelSet::stereo())) {
        for (int i = 0; i < N; ++i) {
            auto& d = defs[i];
            String id = "cc" + String(d.cc), nm = String(secs[d.sec]) + " " + d.name;
            if (d.opts) {
                auto o = StringArray::fromTokens(d.opts, "|", "");
                int def = 0;
                for (int k = 0; k < o.size(); ++k) if (d.vals[k] == d.init) def = k;
                par[i] = new AudioParameterChoice(id, nm, o, def);
            } else {
                par[i] = new AudioParameterInt(id, nm, d.lo, d.hi, d.init);
            }
            addParameter(par[i]);
            last[i] = value(i);
        }
        engine.emit = [this] (int note, int vel) {
            const ScopedLock sl(outLock);
            if (! out) return;
            if (vel > 0) out->sendMessageNow(MidiMessage::noteOn(channel, note, (uint8) vel));
            else         out->sendMessageNow(MidiMessage::noteOff(channel, note));
        };
        engine.start();
        startTimerHz(30);
    }

    ~Proc() override { stopTimer(); in.reset(); engine.stopTimer(); engine.panic(); }

    String patchKey(int msb, int lsb, int prog) const {
        return String(msb) + "_" + String(lsb) + "_" + String(prog);
    }

    int value(int i) const {
        int v = roundToInt(par[i]->convertFrom0to1(par[i]->getValue()));
        return defs[i].opts ? defs[i].vals[v] : v;
    }

    void send(int i) {
        if (out) out->sendMessageNow(MidiMessage::controllerEvent(channel, defs[i].cc, value(i)));
    }

    void sendAll() {
        for (int i = 0; i < N; ++i) send(i);
    }

    void saveCurrentPatch(const String& nm) {
        patchName = nm;
        PatchData pd;
        pd.saved = true;
        pd.name = nm;
        for (int i = 0; i < N; ++i) pd.norm[i] = par[i]->getValue();
        const ScopedLock sl(memLock);
        bankMem[patchKey(bankMsb.load(), bankLsb.load(), program.load())] = pd;
    }

    void applySavedPatchIfExists(int msb, int lsb, int prog) {
        PatchData pd;
        bool found = false;
        {
            const ScopedLock sl(memLock);
            auto it = bankMem.find(patchKey(msb, lsb, prog));
            if (it != bankMem.end() && it->second.saved) {
                pd = it->second;
                found = true;
            }
        }
        if (found) {
            patchName = pd.name;
            for (int i = 0; i < N; ++i) {
                par[i]->setValueNotifyingHost(pd.norm[i]);
                last[i] = value(i);
            }
        } else {
            patchName = "Preset " + String(prog + 1);
        }
    }

    void sendProgramChange(int msb, int lsb, int prog) {
        bankMsb = jlimit(0, 127, msb);
        bankLsb = jlimit(0, 127, lsb);
        program = jlimit(0, 127, prog);

        // Actualiza los knobs de la GUI con lo guardado para este preset (si existe)
        applySavedPatchIfExists(bankMsb.load(), bankLsb.load(), program.load());

        if (out) {
            out->sendMessageNow(MidiMessage::controllerEvent(channel, 0, bankMsb.load()));
            out->sendMessageNow(MidiMessage::controllerEvent(channel, 32, bankLsb.load()));
            out->sendMessageNow(MidiMessage::programChange(channel, program.load()));
        }
    }

    void sendPitchWheel(int val) {
        const ScopedLock sl(outLock);
        if (out) out->sendMessageNow(MidiMessage::pitchWheel(channel, jlimit(0, 16383, val)));
    }

    void sendModWheel(int val) {
        const ScopedLock sl(outLock);
        if (out) out->sendMessageNow(MidiMessage::controllerEvent(channel, 1, jlimit(0, 127, val)));
    }

    void timerCallback() override {
        for (int i = 0; i < N; ++i) {
            int v = value(i);
            if (v != last[i].load()) { last[i] = v; send(i); }
        }
    }

    void handleIncomingMidiMessage(MidiInput*, const MidiMessage& m) override {
        if (m.getChannel() != channel) return;
        if (m.isNoteOnOrOff()) { externalNote(m, false); return; }
        if (m.isProgramChange()) {
            int np = m.getProgramChangeNumber();
            program = np;
            applySavedPatchIfExists(bankMsb.load(), bankLsb.load(), np);
            return;
        }
        if (! m.isController()) return;
        int cc = m.getControllerNumber(), val = m.getControllerValue();
        if (cc == 0)  { bankMsb = jlimit(0, 127, val); return; }
        if (cc == 32) { bankLsb = jlimit(0, 127, val); return; }
        for (int i = 0; i < N; ++i) {
            if (defs[i].cc == cc) {
                int v = jlimit(defs[i].lo, defs[i].hi, val), x = v;
                if (defs[i].opts) {
                    x = 0;
                    int n = StringArray::fromTokens(defs[i].opts, "|", "").size();
                    for (int k = 0; k < n; ++k) if (v >= defs[i].vals[k]) x = k;
                    v = defs[i].vals[x];
                }
                last[i] = v;
                par[i]->setValueNotifyingHost(par[i]->convertTo0to1((float) x));
            }
        }
    }

    // Notas externas (Arp/Seq Ext). thru = false para el puerto de entrada, asi no hay eco al Bree6
    void externalNote(const MidiMessage& m, bool thru) {
        const ScopedLock sl(engine.lock);
        if (m.isNoteOff()) engine.keyUp(m.getNoteNumber());
        else if (engine.ext) engine.keyDown(m.getNoteNumber(), m.getVelocity(), thru);
    }

    void open() {
        engine.panic();
        in.reset();
        { const ScopedLock sl(outLock); out.reset(); }
        if (inId.isNotEmpty()) { in = MidiInput::openDevice(inId, this); if (in) in->start(); }
        if (outId.isNotEmpty()) {
            auto device = MidiOutput::openDevice(outId);
            const ScopedLock sl(outLock);
            out = std::move(device);
        }
    }

    const String getName() const override { return "Bree6 Panel"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(AudioBuffer<float>&, MidiBuffer& midi) override {
        {
            const ScopedLock sl(engine.lock);
            engine.hostBpm = 0;
            engine.hostPlaying = false;
            if (auto* head = getPlayHead())
                if (auto position = head->getPosition()) {
                    engine.hostBpm = position->getBpm().orFallback(0.0);
                    if (auto ppq = position->getPpqPosition()) {
                        engine.hostPpq = *ppq;
                        engine.hostPlaying = position->getIsPlaying();
                    }
                    engine.hostStamp = ArpSeq::now();
                }
        }
        for (const auto meta : midi) {
            const auto m = meta.getMessage();
            if (m.isNoteOnOrOff()) externalNote(m, true);
        }
    }
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override { return 128; }
    int getCurrentProgram() override { return program.load(); }
    void setCurrentProgram(int index) override { sendProgramChange(bankMsb.load(), bankLsb.load(), index); }
    const String getProgramName(int index) override { return "Preset " + String(index + 1); }
    void changeProgramName(int, const String&) override {}

    void getStateInformation(MemoryBlock& m) override {
        String s = inId + "\n" + outId + "\n" + String(channel) + "\n"
                 + String(bankMsb.load()) + "\n" + String(bankLsb.load()) + "\n" + String(program.load()) + "\n" + patchName;
        for (int i = 0; i < N; ++i) s << "\n" << String(par[i]->getValue(), 6);
        {
            const ScopedLock sl(memLock);
            for (auto& kv : bankMem) {
                if (! kv.second.saved) continue;
                s << "\n@PATCH|" << kv.first << "|" << kv.second.name.replace("|", " ");
                for (int i = 0; i < N; ++i) s << "|" << String(kv.second.norm[i], 5);
            }
        }
        {
            const ScopedLock sl(engine.lock);
            s << "\n@ARP|" << engine.settingsToString() << "\n@SEQ|" << engine.seqToString();
        }
        MemoryOutputStream(m, false).writeText(s, false, false, nullptr);
    }

    void setStateInformation(const void* d, int n) override {
        auto a = StringArray::fromLines(String::fromUTF8((const char*) d, n));
        if (a.size() < 3) return;
        inId = a[0]; outId = a[1]; channel = jlimit(1, 16, a[2].getIntValue());
        int offset = 3;
        if (a.size() >= N + 7) {
            bankMsb = jlimit(0, 127, a[3].getIntValue());
            bankLsb = jlimit(0, 127, a[4].getIntValue());
            program = jlimit(0, 127, a[5].getIntValue());
            patchName = a[6];
            offset = 7;
        }
        for (int i = 0; i < N && i + offset < a.size(); ++i) {
            par[i]->setValueNotifyingHost(a[i + offset].getFloatValue());
            last[i] = value(i);
        }
        {
            const ScopedLock sl(memLock);
            bankMem.clear();
            for (int line = offset + N; line < a.size(); ++line) {
                if (! a[line].startsWith("@PATCH|")) continue;
                auto tok = StringArray::fromTokens(a[line], "|", "");
                if (tok.size() >= 3 + N) {
                    PatchData pd;
                    pd.saved = true;
                    pd.name = tok[2];
                    for (int i = 0; i < N; ++i) pd.norm[i] = tok[3 + i].getFloatValue();
                    bankMem[tok[1]] = pd;
                }
            }
        }
        open();
        for (auto& line : a) {
            if (line.startsWith("@ARP|")) engine.settingsFromString(line.substring(5));
            if (line.startsWith("@SEQ|")) engine.seqFromString(line.substring(5));
        }
    }
};

struct Editor : AudioProcessorEditor, Timer, MidiKeyboardStateListener {
    Proc& p;
    Bree6LookAndFeel lnf;
    ArpSeqPanel arpSeq { p.engine };
    TooltipWindow tooltips { this };

    Label titleLbl { {}, "Panel 6" };
    ComboBox inBox, outBox, chBox, bankBox, subBox;
    TextButton presetBtns[8];
    Slider presetEncoder { Slider::RotaryHorizontalVerticalDrag, Slider::NoTextBox };
    Label presetEncLbl { {}, "001" };
    TextEditor nameEdit;
    TextButton saveBtn { "Guardar" }, sendAllBtn { "Enviar todo" };

    MidiKeyboardState kbdState;
    MidiKeyboardComponent kbd { kbdState, MidiKeyboardComponent::horizontalKeyboard };
    TextButton octDown { "Octava -" }, octUp { "Octava +" };
    Slider pitchWheel { Slider::LinearVertical, Slider::NoTextBox };
    Slider modWheel { Slider::LinearVertical, Slider::NoTextBox };
    Label pitchLbl { {}, "Pitch" }, modLbl { {}, "Mod" };
    int baseOctave = 3;
    int lastShownProg = -1;

    OwnedArray<Slider> sliders;
    OwnedArray<ComboBox> combos;
    OwnedArray<Label> labels;
    Component* ctl[N];
    Array<MidiDeviceInfo> ins = MidiInput::getAvailableDevices();
    Array<MidiDeviceInfo> outs = MidiOutput::getAvailableDevices();

    Editor(Proc& pr) : AudioProcessorEditor(pr), p(pr) {
        setLookAndFeel(&lnf);

        titleLbl.setFont(Font(18.0f, Font::bold));
        titleLbl.setColour(Label::textColourId, Colour(0xffeef3f7));
        addAndMakeVisible(titleLbl);

        inBox.setTextWhenNothingSelected("Entrada MIDI");
        for (int i = 0; i < ins.size(); ++i) {
            inBox.addItem(ins[i].name, i + 1);
            if (ins[i].identifier == p.inId) inBox.setSelectedId(i + 1, dontSendNotification);
        }
        inBox.onChange = [this] {
            if (inBox.getSelectedId() > 0) {
                p.inId = ins[inBox.getSelectedId() - 1].identifier;
                p.open();
            }
        };
        addAndMakeVisible(inBox);

        outBox.setTextWhenNothingSelected("Salida MIDI");
        for (int i = 0; i < outs.size(); ++i) {
            outBox.addItem(outs[i].name, i + 1);
            if (outs[i].identifier == p.outId) outBox.setSelectedId(i + 1, dontSendNotification);
        }
        outBox.onChange = [this] {
            if (outBox.getSelectedId() > 0) {
                p.outId = outs[outBox.getSelectedId() - 1].identifier;
                p.open();
            }
        };
        addAndMakeVisible(outBox);

        for (int c = 1; c <= 16; ++c) chBox.addItem("Can " + String(c), c);
        chBox.setSelectedId(p.channel, dontSendNotification);
        chBox.onChange = [this] { p.engine.panic(); p.channel = chBox.getSelectedId(); };
        addAndMakeVisible(chBox);

        for (int b = 0; b < 8; ++b) {
            bankBox.addItem("Banco " + String(b + 1), b + 1);
            subBox.addItem("Sub " + String(b + 1), b + 1);
        }
        auto triggerBank = [this] {
            p.sendProgramChange(bankBox.getSelectedId() - 1, subBox.getSelectedId() - 1, p.program.load());
        };
        bankBox.onChange = triggerBank;
        subBox.onChange = triggerBank;
        addAndMakeVisible(bankBox);
        addAndMakeVisible(subBox);

        for (int k = 0; k < 8; ++k) {
            presetBtns[k].setButtonText(String(k + 1));
            presetBtns[k].onClick = [this, k] {
                int base = (p.program.load() / 8) * 8;
                p.sendProgramChange(p.bankMsb.load(), p.bankLsb.load(), jlimit(0, 127, base + k));
            };
            addAndMakeVisible(presetBtns[k]);
        }

        presetEncoder.setRange(0, 127, 1);
        presetEncoder.setRotaryParameters(MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        presetEncoder.onValueChange = [this] {
            int np = (int) presetEncoder.getValue();
            presetEncLbl.setText(String(np + 1).paddedLeft('0', 3), dontSendNotification);
            p.sendProgramChange(p.bankMsb.load(), p.bankLsb.load(), np);
        };
        addAndMakeVisible(presetEncoder);

        presetEncLbl.setJustificationType(Justification::centred);
        presetEncLbl.setFont(Font(11.0f, Font::bold));
        addAndMakeVisible(presetEncLbl);

        nameEdit.setTextToShowWhenEmpty("Nombre", Colour(0xff7d8a96));
        nameEdit.setText(p.patchName, dontSendNotification);
        nameEdit.onTextChange = [this] { p.patchName = nameEdit.getText(); };
        addAndMakeVisible(nameEdit);

        saveBtn.onClick = [this] { p.saveCurrentPatch(nameEdit.getText()); };
        sendAllBtn.onClick = [this] { p.sendAll(); };
        addAndMakeVisible(saveBtn);
        addAndMakeVisible(sendAllBtn);

        // Barra superior (Entrada + Salida + Canal + Banco/Sub + 1-8 + Encoder + Nombre + Guardar + Enviar)
        titleLbl.setBounds(14, 12, 72, 28);
        inBox.setBounds(88, 12, 130, 28);
        outBox.setBounds(224, 12, 130, 28);
        chBox.setBounds(360, 12, 68, 28);
        bankBox.setBounds(434, 12, 82, 28);
        subBox.setBounds(522, 12, 68, 28);
        for (int k = 0; k < 8; ++k) presetBtns[k].setBounds(598 + k * 24, 13, 22, 26);
        presetEncoder.setBounds(796, 6, 36, 36);
        presetEncLbl.setBounds(792, 38, 44, 14);
        nameEdit.setBounds(842, 12, 148, 28);
        saveBtn.setBounds(996, 12, 74, 28);
        sendAllBtn.setBounds(1076, 12, 90, 28);

        auto placeControl = [this](int idx, int x, int y, int w, int h, bool isCombo) {
            auto& d = defs[idx];
            auto* l = labels.add(new Label({}, d.name));
            l->setJustificationType(Justification::centred);
            l->setFont(Font(12.0f));
            l->setBounds(x, y, w, 16);
            addAndMakeVisible(l);
            if (isCombo) {
                auto* c = combos.add(new ComboBox());
                c->addItemList(StringArray::fromTokens(d.opts, "|", ""), 1);
                c->setBounds(x + 2, y + 20, w - 4, 24);
                c->onChange = [this, idx, c] { *static_cast<AudioParameterChoice*>(p.par[idx]) = c->getSelectedId() - 1; };
                addAndMakeVisible(c);
                ctl[idx] = c;
            } else {
                auto* s = sliders.add(new Slider(Slider::RotaryHorizontalVerticalDrag, Slider::TextBoxBelow));
                s->setRange(d.lo, d.hi, 1);
                s->setTextBoxStyle(Slider::TextBoxBelow, false, 40, 15);
                if (d.cc == 43 || d.cc == 35) s->textFromValueFunction = [](double v) { return String((int) v - 64); };
                s->setBounds(x, y + 16, w, h - 16);
                s->onDragStart = [this, idx] { p.par[idx]->beginChangeGesture(); };
                s->onDragEnd = [this, idx] { p.par[idx]->endChangeGesture(); };
                s->onValueChange = [this, idx, s] { *static_cast<AudioParameterInt*>(p.par[idx]) = (int) s->getValue(); };
                addAndMakeVisible(s);
                ctl[idx] = s;
            }
        };

        // 0: Oscilador
        placeControl(0,  26,  86, 82, 74, true);
        placeControl(1, 114,  86, 82, 86, false);
        placeControl(2, 198,  86, 82, 86, false);
        placeControl(3,  26, 174, 82, 82, false);
        placeControl(4, 114, 174, 82, 82, false);
        placeControl(5, 198, 174, 82, 82, false);

        // 1: Filtro
        placeControl(6,  310,  86, 80, 82, false);
        placeControl(7,  392,  86, 80, 82, false);
        placeControl(8,  474,  86, 80, 82, false);
        placeControl(9,  556,  86, 80, 82, false);
        placeControl(10, 310, 174, 80, 82, false);
        placeControl(11, 392, 174, 80, 82, false);
        placeControl(12, 474, 174, 80, 82, false);
        placeControl(13, 556, 174, 80, 82, false);

        // 2: Amplificador
        placeControl(14, 666,  86, 80, 82, false);
        placeControl(15, 748,  86, 80, 82, false);
        placeControl(16, 830,  86, 80, 82, false);
        placeControl(17, 666, 174, 80, 82, false);
        placeControl(18, 748, 174, 80, 82, false);

        // 3: LFO
        placeControl(19, 954,  86, 190, 56, true);
        placeControl(20, 1009, 162, 82, 88, false);

        // 4: Envolvente 1
        placeControl(21,  24, 310, 65, 92, false);
        placeControl(22,  91, 310, 65, 92, false);
        placeControl(23, 158, 310, 65, 92, false);
        placeControl(24, 225, 310, 65, 92, false);

        // 5: Envolvente 2
        placeControl(25, 316, 310, 65, 92, false);
        placeControl(26, 383, 310, 65, 92, false);
        placeControl(27, 450, 310, 65, 92, false);
        placeControl(28, 517, 310, 65, 92, false);

        // 6: Voces
        placeControl(29, 610, 296, 88, 60, true);
        placeControl(30, 706, 296, 82, 72, false);
        placeControl(31, 794, 296, 82, 72, false);
        placeControl(32, 610, 368, 82, 72, false);
        placeControl(33, 706, 368, 82, 72, false);
        placeControl(34, 794, 368, 82, 72, false);

        // 7: Efectos
        placeControl(35, 928,  296, 92, 72, false);
        placeControl(36, 1044, 296, 92, 72, false);
        placeControl(37, 928,  368, 92, 72, false);
        placeControl(38, 1044, 368, 92, 72, false);

        addAndMakeVisible(arpSeq);
        arpSeq.setTopLeftPosition(14, 456);

        // Teclado + ruedas
        octDown.onClick = [this] { baseOctave = jlimit(0, 6, baseOctave - 1); kbd.setLowestVisibleKey(baseOctave * 12); };
        octUp.onClick   = [this] { baseOctave = jlimit(0, 6, baseOctave + 1); kbd.setLowestVisibleKey(baseOctave * 12); };
        addAndMakeVisible(octDown);
        addAndMakeVisible(octUp);
        octDown.setBounds(112, 624, 82, 24);
        octUp.setBounds(200, 624, 82, 24);

        pitchWheel.setRange(0, 16383, 1);
        pitchWheel.setValue(8192, dontSendNotification);
        pitchWheel.onValueChange = [this] { p.sendPitchWheel((int) pitchWheel.getValue()); };
        pitchWheel.onDragEnd = [this] { pitchWheel.setValue(8192, sendNotificationAsync); };
        addAndMakeVisible(pitchWheel);
        pitchWheel.setBounds(24, 652, 28, 146);

        modWheel.setRange(0, 127, 1);
        modWheel.setValue(0, dontSendNotification);
        modWheel.onValueChange = [this] { p.sendModWheel((int) modWheel.getValue()); };
        addAndMakeVisible(modWheel);
        modWheel.setBounds(64, 652, 28, 146);

        pitchLbl.setJustificationType(Justification::centred);
        modLbl.setJustificationType(Justification::centred);
        pitchLbl.setBounds(16, 800, 44, 16);
        modLbl.setBounds(56, 800, 44, 16);
        addAndMakeVisible(pitchLbl);
        addAndMakeVisible(modLbl);

        kbdState.addListener(this);
        kbd.setLowestVisibleKey(baseOctave * 12);
        kbd.setKeyWidth(34.0f);
        kbd.setBounds(112, 654, 1054, 160);
        addAndMakeVisible(kbd);

        setSize(1180, 830);
        timerCallback();
        startTimerHz(20);
    }

    ~Editor() override {
        kbdState.removeListener(this);
        setLookAndFeel(nullptr);
    }

    void handleNoteOn(MidiKeyboardState*, int, int midiNoteNumber, float velocity) override {
        p.engine.keyDown(midiNoteNumber, jlimit(1, 127, roundToInt(velocity * 127.0f)));
    }
    void handleNoteOff(MidiKeyboardState*, int, int midiNoteNumber, float) override {
        p.engine.keyUp(midiNoteNumber);
    }

    void timerCallback() override {
        for (int i = 0; i < N; ++i) {
            int v = roundToInt(p.par[i]->convertFrom0to1(p.par[i]->getValue()));
            if (defs[i].opts) {
                static_cast<ComboBox*>(ctl[i])->setSelectedId(v + 1, dontSendNotification);
            } else {
                auto* s = static_cast<Slider*>(ctl[i]);
                if (! s->isMouseButtonDown()) { s->setValue(v, dontSendNotification); s->updateText(); }
            }
        }
        bankBox.setSelectedId(jlimit(1, 8, p.bankMsb.load() + 1), dontSendNotification);
        subBox.setSelectedId(jlimit(1, 8, p.bankLsb.load() + 1), dontSendNotification);

        int prog = p.program.load();
        if (prog != lastShownProg) {
            lastShownProg = prog;
            nameEdit.setText(p.patchName, dontSendNotification);
        }

        int activeSlot = prog % 8;
        for (int k = 0; k < 8; ++k) {
            presetBtns[k].setColour(TextButton::buttonColourId,
                k == activeSlot ? Colour(0xffe89935) : Colour(0xff2a343f));
            presetBtns[k].setColour(TextButton::textColourOffId,
                k == activeSlot ? Colour(0xff14191f) : Colour(0xffe6edf3));
        }
        if (! presetEncoder.isMouseButtonDown()) {
            presetEncoder.setValue(prog, dontSendNotification);
            presetEncLbl.setText(String(prog + 1).paddedLeft('0', 3), dontSendNotification);
        }
    }

    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff1e242b));

        auto drawCard = [&](float x, float y, float w, float h, const char* title) {
            g.setColour(Colour(0xff26313c));
            g.fillRoundedRectangle(x, y, w, h, 8.0f);
            g.setColour(Colour(0xff384654));
            g.drawRoundedRectangle(x, y, w, h, 8.0f, 1.0f);
            g.setColour(Colour(0xffe89935));
            g.setFont(Font(14.0f, Font::bold));
            g.drawText(title, (int) x + 12, (int) y + 8, (int) w - 24, 18, Justification::centredLeft);
        };

        drawCard(14,  58, 274, 202, "Oscilador");
        drawCard(298, 58, 346, 202, "Filtro");
        drawCard(654, 58, 268, 202, "Amplificador");
        drawCard(932, 58, 234, 202, "LFO");
        drawCard(14,  272, 282, 172, "Envolvente 1");
        drawCard(306, 272, 282, 172, "Envolvente 2");
        drawCard(598, 272, 292, 172, "Voces");
        drawCard(900, 272, 266, 172, "Efectos");
    }
};

AudioProcessorEditor* Proc::createEditor() { return new Editor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Proc(); }
