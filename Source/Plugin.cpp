#include <juce_audio_utils/juce_audio_utils.h>
using namespace juce;

struct Def { int cc; const char* name; int sec, lo, hi, init; const char* opts; int vals[7]; };
static const char* secs[] = { "OSCILADOR", "FILTRO", "ENV 1", "ENV 2", "LFO / AMP", "EFECTOS / VOZ" };
static const Def defs[] = {
 {14,"Onda",0,0,127,16,"Saw|Pulse|Saw+Pulse|Sub|Saw+Sub|Pulse+Sub|Saw+Pulse+Sub",{16,32,48,64,80,96,112}},
 {15,"PW",0,0,127,64},{41,"Nivel",0,0,127,100},{37,"Detune",0,0,127,64},{5,"Glide",0,0,127,0},{43,"Transpose",0,16,112,64},
 {40,"Bend range",0,0,127,0},{22,"LFO pitch",0,0,127,0},{26,"LFO PWM",0,0,127,0},{39,"Rueda LFO",0,0,127,0},{42,"AT LFO",0,0,127,0},
 {74,"Cutoff",1,0,127,127},{71,"Resonance",1,0,127,0},{89,"Env 1",1,0,127,0},{90,"LFO",1,0,127,0},{85,"Keyboard",1,0,127,0},
 {86,"Velocity",1,0,127,0},{87,"Aftertouch",1,0,127,0},{88,"Mod wheel",1,0,127,0},
 {16,"Attack",2,0,127,0},{17,"Decay",2,0,127,64},{18,"Sustain",2,0,127,100},{19,"Release",2,0,127,20},
 {80,"Attack",3,0,127,0},{81,"Decay",3,0,127,64},{82,"Sustain",3,0,127,127},{83,"Release",3,0,127,20},
 {53,"Forma",4,0,127,0,"Triangle|Ramp up|Ramp down|Square|Noise / S&H",{0,16,32,48,64}},
 {76,"Rate",4,0,127,64},{94,"Velocity amp",4,0,127,0},{93,"Key amp",4,0,127,0},{103,"LFO amp",4,0,127,0},
 {111,"Delay time",5,0,127,40},{112,"Feedback",5,0,127,30},{12,"Delay mix",5,0,127,0},{13,"Chorus",5,0,127,0},
 {36,"Modo voz",5,0,127,0,"Poly stereo|Poly|Mono|Unison",{0,32,64,96}},{35,"Intervalo",5,52,76,64},{7,"Volumen",5,0,127,100}
};
constexpr int N = (int) numElementsInArray(defs);

struct Proc : AudioProcessor, Timer, MidiInputCallback {
    RangedAudioParameter* par[N];
    std::atomic<int> last[N];
    std::atomic<int> bankMsb { 0 }, bankLsb { 0 }, program { 0 };
    String inId, outId;
    int channel = 1;
    std::unique_ptr<MidiInput> in;
    std::unique_ptr<MidiOutput> out;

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
        startTimerHz(30);
    }

    ~Proc() override { stopTimer(); in.reset(); }

    int value(int i) const {
        int v = roundToInt(par[i]->convertFrom0to1(par[i]->getValue()));
        return defs[i].opts ? defs[i].vals[v] : v;
    }

    void send(int i) {
        if (out) out->sendMessageNow(MidiMessage::controllerEvent(channel, defs[i].cc, value(i)));
    }

    void sendProgramChange(int msb, int lsb, int prog) {
        bankMsb = jlimit(0, 127, msb);
        bankLsb = jlimit(0, 127, lsb);
        program = jlimit(0, 127, prog);
        if (out) {
            out->sendMessageNow(MidiMessage::controllerEvent(channel, 0, bankMsb.load()));   // Bank MSB
            out->sendMessageNow(MidiMessage::controllerEvent(channel, 32, bankLsb.load()));  // Bank LSB
            out->sendMessageNow(MidiMessage::programChange(channel, program.load()));
        }
    }

    void timerCallback() override {
        for (int i = 0; i < N; ++i) {
            int v = value(i);
            if (v != last[i].load()) { last[i] = v; send(i); }
        }
    }

    void handleIncomingMidiMessage(MidiInput*, const MidiMessage& m) override {
        if (m.getChannel() != channel) return;

        if (m.isProgramChange()) {
            program = m.getProgramChangeNumber();
            return;
        }

        if (! m.isController()) return;
        int cc = m.getControllerNumber();
        int val = m.getControllerValue();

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

    void open() {
        in.reset(); out.reset();
        if (inId.isNotEmpty()) { in = MidiInput::openDevice(inId, this); if (in) in->start(); }
        if (outId.isNotEmpty()) out = MidiOutput::openDevice(outId);
    }

    const String getName() const override { return "Bree6 Panel"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(AudioBuffer<float>&, MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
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
                 + String(bankMsb.load()) + "\n" + String(bankLsb.load()) + "\n" + String(program.load());
        for (int i = 0; i < N; ++i) s << "\n" << String(par[i]->getValue(), 6);
        MemoryOutputStream(m, false).writeText(s, false, false, nullptr);
    }

    void setStateInformation(const void* d, int n) override {
        auto a = StringArray::fromLines(String::fromUTF8((const char*) d, n));
        if (a.size() < 3) return;
        inId = a[0]; outId = a[1]; channel = jlimit(1, 16, a[2].getIntValue());
        int offset = 3;
        if (a.size() >= N + 6) {
            bankMsb = jlimit(0, 127, a[3].getIntValue());
            bankLsb = jlimit(0, 127, a[4].getIntValue());
            program = jlimit(0, 127, a[5].getIntValue());
            offset = 6;
        }
        for (int i = 0; i < N && i + offset < a.size(); ++i) {
            par[i]->setValueNotifyingHost(a[i + offset].getFloatValue());
            last[i] = value(i);
        }
        open();
    }
};

struct Editor : AudioProcessorEditor, Timer {
    Proc& p;
    ComboBox inBox, outBox, ch;
    TextButton all { "Enviar todo" };
    Label status;

    // Controles de Banco / Sub-banco / Preset
    Label bankLbl { {}, "Banco" }, subBankLbl { {}, "Sub" }, presetLbl { {}, "Preset" };
    ComboBox bankBox, subBankBox, presetBox;
    TextButton prevBtn { "-" }, nextBtn { "+" };
    Slider encoder { Slider::RotaryHorizontalVerticalDrag, Slider::NoTextBox };

    OwnedArray<Slider> sliders;
    OwnedArray<ComboBox> combos;
    OwnedArray<Label> labels;
    Component* ctl[N];
    Array<MidiDeviceInfo> ins = MidiInput::getAvailableDevices(), outs = MidiOutput::getAvailableDevices();

    Editor(Proc& pr) : AudioProcessorEditor(pr), p(pr) {
        getLookAndFeel().setColour(Slider::rotarySliderFillColourId, Colour(0xffe4f2ff));

        for (auto* c : std::initializer_list<Component*>{
            &inBox, &outBox, &ch, &all, &status,
            &bankLbl, &bankBox, &subBankLbl, &subBankBox,
            &presetLbl, &prevBtn, &presetBox, &nextBtn, &encoder
        }) addAndMakeVisible(c);

        inBox.setTextWhenNothingSelected("Entrada MIDI");
        outBox.setTextWhenNothingSelected("Salida MIDI");
        for (int i = 0; i < ins.size(); ++i) { inBox.addItem(ins[i].name, i + 1); if (ins[i].identifier == p.inId) inBox.setSelectedId(i + 1, dontSendNotification); }
        for (int i = 0; i < outs.size(); ++i) { outBox.addItem(outs[i].name, i + 1); if (outs[i].identifier == p.outId) outBox.setSelectedId(i + 1, dontSendNotification); }
        for (int c = 1; c <= 16; ++c) ch.addItem("Canal " + String(c), c);
        ch.setSelectedId(p.channel, dontSendNotification);
        ch.onChange = [this] { p.channel = ch.getSelectedId(); };
        inBox.onChange = [this] { p.inId = ins[inBox.getSelectedId() - 1].identifier; p.open(); };
        outBox.onChange = [this] { p.outId = outs[outBox.getSelectedId() - 1].identifier; p.open(); };
        all.onClick = [this] { for (int i = 0; i < N; ++i) p.send(i); };

        // Poblar Banco, Sub-banco y Preset (1..128 visual, 0..127 MIDI)
        for (int b = 0; b < 128; ++b) {
            bankBox.addItem(String(b), b + 1);
            subBankBox.addItem(String(b), b + 1);
            presetBox.addItem(String(b + 1).paddedLeft('0', 3), b + 1);
        }

        auto sendNow = [this] {
            p.sendProgramChange(bankBox.getSelectedId() - 1, subBankBox.getSelectedId() - 1, presetBox.getSelectedId() - 1);
        };

        bankBox.onChange = sendNow;
        subBankBox.onChange = sendNow;
        presetBox.onChange = [this, sendNow] {
            encoder.setValue(presetBox.getSelectedId() - 1, dontSendNotification);
            sendNow();
        };

        prevBtn.onClick = [this] {
            int np = (p.program.load() + 127) % 128;
            p.sendProgramChange(p.bankMsb.load(), p.bankLsb.load(), np);
        };

        nextBtn.onClick = [this] {
            int np = (p.program.load() + 1) % 128;
            p.sendProgramChange(p.bankMsb.load(), p.bankLsb.load(), np);
        };

        encoder.setRange(0, 127, 1);
        encoder.setRotaryParameters(MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        encoder.onValueChange = [this] {
            int np = (int) encoder.getValue();
            p.sendProgramChange(p.bankMsb.load(), p.bankLsb.load(), np);
        };

        // Fila 1: MIDI I/O
        inBox.setBounds(10, 10, 280, 28);
        outBox.setBounds(300, 10, 280, 28);
        ch.setBounds(590, 10, 110, 28);
        all.setBounds(710, 10, 120, 28);
        status.setBounds(840, 10, 140, 28);

        // Fila 2: Banco / Sub / Preset + - / Encoder
        bankLbl.setBounds(10, 48, 50, 26);
        bankBox.setBounds(60, 48, 70, 26);
        subBankLbl.setBounds(140, 48, 35, 26);
        subBankBox.setBounds(175, 48, 70, 26);
        presetLbl.setBounds(260, 48, 50, 26);
        prevBtn.setBounds(312, 48, 34, 26);
        presetBox.setBounds(350, 48, 84, 26);
        nextBtn.setBounds(438, 48, 34, 26);
        encoder.setBounds(482, 42, 38, 38);

        int row[6] = {};
        for (int i = 0; i < N; ++i) {
            auto& d = defs[i];
            int n = row[d.sec]++, x = 10 + d.sec * 164 + (n % 2) * 80, y = 114 + (n / 2) * 92;
            auto* l = labels.add(new Label({}, d.name));
            l->setJustificationType(Justification::centred);
            addAndMakeVisible(l);
            l->setBounds(x, y, 80, 18);
            if (d.opts) {
                auto* c = combos.add(new ComboBox());
                c->addItemList(StringArray::fromTokens(d.opts, "|", ""), 1);
                addAndMakeVisible(c);
                c->setBounds(x + 2, y + 30, 76, 26);
                ctl[i] = c;
                c->onChange = [this, i, c] { *static_cast<AudioParameterChoice*>(p.par[i]) = c->getSelectedId() - 1; };
            } else {
                auto* s = sliders.add(new Slider(Slider::RotaryHorizontalVerticalDrag, Slider::TextBoxBelow));
                addAndMakeVisible(s);
                s->setRange(d.lo, d.hi, 1);
                s->setTextBoxStyle(Slider::TextBoxBelow, false, 46, 16);
                if (d.cc == 43 || d.cc == 35) s->textFromValueFunction = [](double v) { return String((int) v - 64); };
                s->setBounds(x, y + 16, 80, 74);
                ctl[i] = s;
                s->onDragStart = [this, i] { p.par[i]->beginChangeGesture(); };
                s->onDragEnd = [this, i] { p.par[i]->endChangeGesture(); };
                s->onValueChange = [this, i, s] { *static_cast<AudioParameterInt*>(p.par[i]) = (int) s->getValue(); };
            }
        }
        setSize(994, 678);
        timerCallback();
        startTimerHz(20);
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
        bankBox.setSelectedId(p.bankMsb.load() + 1, dontSendNotification);
        subBankBox.setSelectedId(p.bankLsb.load() + 1, dontSendNotification);
        presetBox.setSelectedId(p.program.load() + 1, dontSendNotification);
        if (! encoder.isMouseButtonDown()) encoder.setValue(p.program.load(), dontSendNotification);
        status.setText(p.out ? "Salida OK" : "Sin salida", dontSendNotification);
    }

    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff15171b));
        for (int s = 0; s < 6; ++s) {
            g.setColour(Colour(0xff0b1a2a));
            g.fillRoundedRectangle(10.0f + s * 164, 86.0f, 160.0f, 582.0f, 8.0f);
            g.setColour(Colour(0xffe4f2ff));
            g.setFont(15.0f);
            g.drawText(secs[s], 10 + s * 164, 90, 160, 20, Justification::centred);
        }
    }
};

AudioProcessorEditor* Proc::createEditor() { return new Editor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Proc(); }
