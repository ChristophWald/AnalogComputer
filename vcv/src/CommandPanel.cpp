// Analog Computer "Compumedic" — COMMAND PANEL as one large module (60 HP = 900x380 px), exactly
// like the original machine's bottom row (original machine photo):
// COMPONENT SELECTOR (left, incl. POWER / 1 AMP fuse / REFERENCE) + REPETITIVE OPERATION
// (middle: MODE, rep-rate, LOGIC CLOCK, METER with NULL POT / POLARITY / METER FUNCTION)
// + POTENTIOMETERS A-F (right). Panel: res/CommandPanel.svg = res/ComponentSelector.svg +
// res/RepOp.svg (+270 px) + res/PotBank.svg (+630 px) merged side by side.
// Behavior: identical to the three standalone modules — see their source comments/specs.

#include "plugin.hpp"


struct CommandPanel : Module {
	// ---- COMPONENT SELECTOR section (x 0..270) ----
	enum ParamId {
		ENUMS(CS_BUTTON_PARAM, 8),	// A..H latching pushbuttons
		ENUMS(CS_COMP_PARAM, 8),	// bottle plug per slot
		POWER_PARAM,				// POWER switch/indicator (latching, default on)
		FUSE_PARAM,					// 1 AMP fuse: 0 intact, 1 blown (context menu)
		// ---- REPETITIVE OPERATION section (x 270..630) ----
		MODE_PARAM,					// 0=RESET 1=HOLD 2=OPERATE
		ENUMS(REPRATE_PARAM, 5),		// MAN/20/50/100/200 ms (radio)
		CLOCKRANGE_PARAM,			// .01-.1 s / .1-1 s
		CLOCKFREQ_PARAM,			// 0..1
		ENUMS(METERFN_PARAM, 7),		// NULL VM .15V .5V 1.5V 5.0V 15V NULL POT (radio)
		POLARITY_PARAM,				// 0=-10V 1=OPEN 2=+10V
		NULLPOT_PARAM,				// 0..10 V, 10-turn
		// ---- POTENTIOMETER section (x 630..900) ----
		ENUMS(POT_PARAM, 6),			// pots A-F coefficient 0..10 V
		ENUMS(PB_BUTTON_PARAM, 6),	// per-pot output on/off (latching, default on)
		PARAMS_LEN
	};
	enum InputId {
		IN_AD_INPUT,		// selector group A-D in
		IN_EH_INPUT,		// selector group E-H in
		METER_MINUS_INPUT,	// rep-op meter -
		METER_PLUS_INPUT,	// rep-op meter +
		ENUMS(TOP_INPUT, 6),	// pot top jacks (normalled +10 V)
		ENUMS(BOT_INPUT, 6),	// pot bottom jacks (normalled 0 V)
		INPUTS_LEN
	};
	enum OutputId {
		OUT_AD_OUTPUT,		// selector group A-D out
		OUT_EH_OUTPUT,		// selector group E-H out
		ENUMS(REF_P10_OUTPUT, 2),	// REFERENCE +10V pair
		ENUMS(REF_0_OUTPUT, 2),		// REFERENCE 0V pair
		ENUMS(REF_M10_OUTPUT, 2),	// REFERENCE -10V pair
		CLOCK_OUT_OUTPUT,	// rep-op logic clock (A/D CLOCK)
		SYNC_OUT_OUTPUT,	// oscilloscope sync/sweep
		ENUMS(WIPER_OUTPUT, 6),		// pot wipers
		OUTPUTS_LEN
	};
	enum LightId {
		OVERLOAD_P10_LIGHT,
		OVERLOAD_M10_LIGHT,
		LIGHTS_LEN
	};

	// bottle plug table (same as the standalone selector)
	enum Comp {
		COMP_SHORT, COMP_10K, COMP_100K, COMP_C001, COMP_C01, COMP_1U, COMP_10U, COMP_LEN
	};
	static bool compIsCap(int c) { return c >= COMP_C001; }
	static double compR(int c) {
		switch (c) {
			case COMP_SHORT: return 0.1;
			case COMP_10K: return 1e4;
			default: return 1e5;
		}
	}
	static double compC(int c) {
		switch (c) {
			case COMP_C001: return 1e-8;
			case COMP_C01: return 1e-7;
			case COMP_1U: return 1e-6;
			default: return 1e-5;
		}
	}
	static constexpr double RLOAD = 100e3;
	static constexpr double FIXEDC[8] = {1e-6, 10e-6, 0.0, 0.0, 1e-6, 10e-6, 0.0, 0.0};
	static const char SLOTNAME[8];

	// selector state
	float capU[2] = {};
	float capI[2] = {};
	LampTimer lamp;
	// rep-op state
	float meterValue = 0.f;
	float meterRange = 15.f;
	float repPhase = 0.f;
	float clockPhase = 0.f;
	float clockPulse = 0.f;
	float syncPulse = 0.f;
	float resetTimer = 0.f;		// remaining seconds of the momentary RESET position
	// pot-bank state
	bool latching[6];

	static constexpr int MODE_RESET = 0, MODE_HOLD = 1, MODE_OPERATE = 2;
	static constexpr float RESET_HOLD_TIME = 0.3f;	// how long RESET stays visible before springing back to HOLD

	CommandPanel() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		for (int s = 0; s < 8; s++) {
			configSwitch(CS_BUTTON_PARAM + s, 0.f, 1.f, 0.f, string::f("Slot %c pushbutton", SLOTNAME[s]));
			configParam(CS_COMP_PARAM + s, 0.f, COMP_LEN - 1.f, COMP_SHORT, string::f("Bottle plug %c", SLOTNAME[s]));
		}
		configSwitch(POWER_PARAM, 0.f, 1.f, 1.f, "POWER switch/indicator");
		configParam(FUSE_PARAM, 0.f, 1.f, 0.f, "1 AMP slow-blow fuse (0 = intact, 1 = blown)");
		configInput(IN_AD_INPUT, "In (group A-D)");
		configInput(IN_EH_INPUT, "In (group E-H)");
		configOutput(OUT_AD_OUTPUT, "Out (group A-D)");
		configOutput(OUT_EH_OUTPUT, "Out (group E-H)");
		for (int j = 0; j < 2; j++) {
			configOutput(REF_P10_OUTPUT + j, j ? "REFERENCE +10V jack 2 (paralleled)" : "REFERENCE +10V jack 1");
			configOutput(REF_0_OUTPUT + j, j ? "REFERENCE 0V jack 2 (paralleled)" : "REFERENCE 0V jack 1");
			configOutput(REF_M10_OUTPUT + j, j ? "REFERENCE -10V jack 2 (paralleled)" : "REFERENCE -10V jack 1");
		}
		configLight(OVERLOAD_P10_LIGHT, "REFERENCE OVERLOAD +10V lamp");
		configLight(OVERLOAD_M10_LIGHT, "REFERENCE OVERLOAD -10V lamp");

		configSwitch(MODE_PARAM, 0.f, 2.f, 2.f, "Mode", {"RESET", "HOLD", "OPERATE"});
		static const char* rateNames[5] = {"MAN", "20 ms", "50 ms", "100 ms", "200 ms"};
		for (int i = 0; i < 5; i++)
			configSwitch(REPRATE_PARAM + i, 0.f, 1.f, i == 0 ? 1.f : 0.f, "Rep rate", {rateNames[i]});
		configSwitch(CLOCKRANGE_PARAM, 0.f, 1.f, 0.f, "Logic clock range", {".01-.1 sec", ".1-1 sec"});
		configParam(CLOCKFREQ_PARAM, 0.f, 1.f, 0.5f, "Logic clock frequency");
		static const char* fnNames[7] = {"NULL VM", ".15V", ".5V", "1.5V", "5.0V", "15V", "NULL POT"};
		for (int i = 0; i < 7; i++)
			configSwitch(METERFN_PARAM + i, 0.f, 1.f, i == 5 ? 1.f : 0.f, "Meter function", {fnNames[i]});
		configSwitch(POLARITY_PARAM, 0.f, 2.f, 2.f, "Polarity (null reference)", {"-10V", "OPEN", "+10V"});
		configParam(NULLPOT_PARAM, 0.f, 10.f, 5.f, "NULL POT", " V");
		configInput(METER_MINUS_INPUT, "Meter -");
		configInput(METER_PLUS_INPUT, "Meter +");
		configOutput(CLOCK_OUT_OUTPUT, "Logic clock output (to A/D CLOCK)");
		configOutput(SYNC_OUT_OUTPUT, "Oscilloscope sync/sweep");

		static const char* letters = "ABCDEF";
		for (int i = 0; i < 6; i++) {
			latching[i] = true;
			char name[64];
			snprintf(name, sizeof(name), "Pot %c coefficient (10-turn, 1 turn = 1 V)", letters[i]);
			configParam(POT_PARAM + i, 0.f, 10.f, 5.f, name, " V");
			snprintf(name, sizeof(name), "Pot %c output on/off", letters[i]);
			configSwitch(PB_BUTTON_PARAM + i, 0.f, 1.f, 1.f, name, {"Off", "On"});
			snprintf(name, sizeof(name), "Pot %c top (upper jack)", letters[i]);
			configInput(TOP_INPUT + i, name);
			snprintf(name, sizeof(name), "Pot %c bottom (lower jack)", letters[i]);
			configInput(BOT_INPUT + i, name);
			snprintf(name, sizeof(name), "Pot %c wiper (center jack)", letters[i]);
			configOutput(WIPER_OUTPUT + i, name);
		}
	}

	json_t* dataToJson() override {
		json_t* root = json_object();
		json_t* arr = json_array();
		for (int i = 0; i < 6; i++)
			json_array_append_new(arr, json_boolean(latching[i]));
		json_object_set_new(root, "latching", arr);
		return root;
	}
	void dataFromJson(json_t* root) override {
		json_t* arr = json_object_get(root, "latching");
		if (arr && json_is_array(arr))
			for (int i = 0; i < 6 && i < (int) json_array_size(arr); i++)
				latching[i] = json_boolean_value(json_array_get(arr, i));
	}

	void process(const ProcessArgs& args) override {
		float dt = args.sampleTime;

		// ---- selector: series bottle network per group, Tustin companion for the caps ----
		for (int g = 0; g < 2; g++) {
			int base = g * 4;
			double gR = 0.0, Ceq = 0.0;
			bool any = false;
			for (int s = 0; s < 4; s++) {
				if (params[CS_BUTTON_PARAM + base + s].getValue() < 0.5f)
					continue;
				any = true;
				int c = (int) std::round(params[CS_COMP_PARAM + base + s].getValue());
				if (compIsCap(c))
					Ceq += compC(c);
				else
					gR += 1.0 / compR(c);
				Ceq += FIXEDC[base + s];
			}
			float vin = inputs[IN_AD_INPUT + g].getVoltageSum();
			float vout;
			if (!any) {
				vout = 0.f;
				capU[g] = 0.f;
				capI[g] = 0.f;
			}
			else {
				double R = gR > 0.0 ? 1.0 / gR : 1e12;
				double Gc = 2.0 * Ceq / dt;
				double G = 1.0 / R + Gc;
				double ieq = Gc * capU[g] + capI[g];
				vout = (float) ((G * vin - ieq) / (G + 1.0 / RLOAD));
				double v = vin - vout;
				capU[g] = (float) v;
				capI[g] = (float) (Gc * v - ieq);
			}
			outputs[OUT_AD_OUTPUT + g].setVoltage(vout);
			outputs[OUT_AD_OUTPUT + g].setChannels(1);
		}
		// POWER + fuse gate the ±10 V reference rails; blown fuse -> OVERLOAD lamps
		bool power = params[POWER_PARAM].getValue() >= 0.5f;
		bool fuseOK = params[FUSE_PARAM].getValue() < 0.5f;
		float ref = (power && fuseOK) ? 1.f : 0.f;
		for (int j = 0; j < 2; j++) {
			outputs[REF_P10_OUTPUT + j].setVoltage(10.f * ref);
			outputs[REF_P10_OUTPUT + j].setChannels(1);
			outputs[REF_0_OUTPUT + j].setVoltage(0.f);
			outputs[REF_0_OUTPUT + j].setChannels(1);
			outputs[REF_M10_OUTPUT + j].setVoltage(-10.f * ref);
			outputs[REF_M10_OUTPUT + j].setChannels(1);
		}
		float lightTime = lamp.process(args.sampleTime);
		if (lightTime >= 0.f) {
			float ov = (power && !fuseOK) ? 1.f : 0.f;
			lights[OVERLOAD_P10_LIGHT].setBrightnessSmooth(ov, lightTime);
			lights[OVERLOAD_M10_LIGHT].setBrightnessSmooth(ov, lightTime);
		}

		// ---- rep-op: mode bus, logic clock, meter ----
		int rate = 0;
		for (int i = 1; i < 5; i++)
			if (params[REPRATE_PARAM + i].getValue() > 0.5f)
				rate = i;
		int mode;
		int swMode = (int) params[MODE_PARAM].getValue();
		if (swMode == MODE_RESET && resetTimer <= 0.f)
			resetTimer = RESET_HOLD_TIME;	// start the visible momentary RESET pulse
		if (resetTimer > 0.f) {
			// RESET is momentary: hold the down position (and bus mode RESET) for
			// RESET_HOLD_TIME so it is visible, then spring back to HOLD
			resetTimer -= dt;
			mode = MODE_RESET;
			if (resetTimer <= 0.f && (int) params[MODE_PARAM].getValue() == MODE_RESET)
				params[MODE_PARAM].setValue(MODE_HOLD);
		}
		else if (swMode == MODE_HOLD) {
			mode = MODE_HOLD;
		}
		else if (rate == 0) {
			mode = swMode;
		}
		else {
			static const float xms[4] = {20.f, 50.f, 100.f, 200.f};
			float period = 2.f * xms[rate - 1] / 1000.f;
			repPhase += dt / period;
			if (repPhase >= 1.f) {
				repPhase -= 1.f;
				syncPulse = 1.5f / 1000.f;
			}
			mode = (repPhase < 0.5f) ? MODE_OPERATE : MODE_RESET;
		}
		g_bus.mode.store(mode);
		if (syncPulse > 0.f) syncPulse -= dt;
		outputs[SYNC_OUT_OUTPUT].setVoltage(syncPulse > 0.f ? 10.f : 0.f);
		outputs[SYNC_OUT_OUTPUT].setChannels(1);

		float fmin = params[CLOCKRANGE_PARAM].getValue() > 0.5f ? 1.f : 10.f;
		float f = fmin * std::pow(10.f, params[CLOCKFREQ_PARAM].getValue());
		clockPhase += f * dt;
		if (clockPhase >= 1.f) {
			clockPhase -= 1.f;
			clockPulse = 1.5f / 1000.f;
			g_bus.clockTick.fetch_add(1);
		}
		if (clockPulse > 0.f) clockPulse -= dt;
		outputs[CLOCK_OUT_OUTPUT].setVoltage(clockPulse > 0.f ? 10.f : 0.f);
		outputs[CLOCK_OUT_OUTPUT].setChannels(1);

		float vm = inputs[METER_MINUS_INPUT].getVoltageSum();
		float vp = inputs[METER_PLUS_INPUT].getVoltageSum();
		float diff = vp - vm;
		int fn = 5;
		for (int i = 0; i < 7; i++)
			if (params[METERFN_PARAM + i].getValue() > 0.5f)
				fn = i;
		float nullpot = params[NULLPOT_PARAM].getValue();
		int pol = (int) params[POLARITY_PARAM].getValue();
		int polSign = pol == 2 ? 1 : (pol == 0 ? -1 : 0);
		static const float* ranges = METER_RANGES;
		if (fn >= 1 && fn <= 5) {
			meterRange = ranges[fn - 1];
			meterValue = diff;
		}
		else {
			meterRange = 10.f;
			meterValue = diff - nullpot * polSign;
		}

		// ---- pot bank: buffered dividers ----
		for (int i = 0; i < 6; i++) {
			float top = inputs[TOP_INPUT + i].isConnected() ? inputs[TOP_INPUT + i].getVoltageSum() : 10.f;
			float bot = inputs[BOT_INPUT + i].isConnected() ? inputs[BOT_INPUT + i].getVoltageSum() : 0.f;
			float k = params[POT_PARAM + i].getValue() / 10.f;
			float wiper = bot + k * (top - bot);
			if (params[PB_BUTTON_PARAM + i].getValue() < 0.5f)
				wiper = 0.f;
			outputs[WIPER_OUTPUT + i].setVoltage(wiper);
			outputs[WIPER_OUTPUT + i].setChannels(1);
		}
	}
};

const char CommandPanel::SLOTNAME[8] = {'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H'};
constexpr double CommandPanel::FIXEDC[8];


// ---- widget helper structs (Cp-prefixed copies of the standalone modules' widgets) ----

struct CpSelButton : app::SvgSwitch {	// selector slot pushbuttons (portrait rockers)
	CpSelButton() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SelButton0.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SelButton1.svg")));
	}
};

struct CpPowerLamp : app::ParamWidget {	// POWER illuminated pushbutton
	void draw(const DrawArgs& args) override {
		engine::ParamQuantity* pq = getParamQuantity();
		bool on = pq && pq->getValue() >= 0.5f;
		float cx = box.size.x / 2, cy = box.size.y / 2;
		float r = std::min(box.size.x, box.size.y) / 2.f - 1.f;
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, cx, cy, r);
		nvgFillColor(args.vg, on ? nvgRGB(0xc8, 0x2a, 0x22) : nvgRGB(0x54, 0x22, 0x1e));
		nvgFill(args.vg);
		nvgStrokeColor(args.vg, nvgRGB(0x0e, 0x0d, 0x0b));
		nvgStrokeWidth(args.vg, 1.5f);
		nvgStroke(args.vg);
		if (on) {
			nvgBeginPath(args.vg);
			nvgCircle(args.vg, cx, cy, r * 0.55f);
			nvgFillColor(args.vg, nvgRGBA(0xff, 0x70, 0x60, 0xb0));
			nvgFill(args.vg);
		}
	}
	void onButton(const event::Button& e) override {
		if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT) {
			engine::ParamQuantity* pq = getParamQuantity();
			if (pq)
				pq->setValue(pq->getValue() >= 0.5f ? pq->getMinValue() : pq->getMaxValue());
			e.consume(this);
		}
	}
};

struct CpFuseWidget : widget::Widget {	// 1 AMP fuse cap
	CommandPanel* module = NULL;
	void draw(const DrawArgs& args) override {
		bool blown = module && module->params[CommandPanel::FUSE_PARAM].getValue() >= 0.5f;
		float cx = box.size.x / 2, cy = box.size.y / 2;
		float r = box.size.x / 2.f - 1.f;
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, cx, cy, r);
		nvgFillColor(args.vg, blown ? nvgRGB(0x26, 0x22, 0x1f) : nvgRGB(0xc9, 0xa8, 0x6a));
		nvgFill(args.vg);
		nvgStrokeColor(args.vg, blown ? nvgRGB(0xb0, 0x30, 0x30) : nvgRGB(0x6f, 0x6a, 0x5e));
		nvgStrokeWidth(args.vg, 1.5f);
		nvgStroke(args.vg);
		std::shared_ptr<window::Font> font = APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));
		if (font) {
			nvgFontFaceId(args.vg, font->handle);
			nvgFontSize(args.vg, 6.5f);
			nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgFillColor(args.vg, blown ? nvgRGB(0xd8, 0x50, 0x40) : nvgRGB(0x1c, 0x1a, 0x16));
			nvgText(args.vg, cx, cy + 0.5f, blown ? "BLOWN" : "1 AMP", NULL);
		}
	}
};

struct CpRadioToggle : app::SvgSwitch {	// rep-op radio buttons (Meter button art)
	int firstParam = 0;
	int count = 0;
	CpRadioToggle() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/MeterButton0.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/MeterButton1.svg")));
	}
	void onChange(const ChangeEvent& e) override {
		app::SvgSwitch::onChange(e);
		engine::ParamQuantity* pq = getParamQuantity();
		if (pq && module && pq->getValue() > 0.5f) {
			for (int i = 0; i < count; i++) {
				int id = firstParam + i;
				if (id != paramId)
					module->params[id].setValue(0.f);
			}
		}
	}
};

struct CpArtSwitch3 : app::SvgSwitch {	// vertical 3-way (MODE): down/middle/up
	CpArtSwitch3() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchDown.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchMiddle.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchUp.svg")));
	}
	// Same behavior as RepOpSmall's MODE switch: position-sensitive click (stock Rack
	// switches just cycle on every click) — click the upper third of the switch SVG for
	// OPERATE (up), middle third for HOLD, lower third for RESET (down; momentary, see
	// CommandPanel::process).
	void onButton(const event::Button& e) override {
		if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT && (e.mods & RACK_MOD_MASK) == 0) {
			engine::ParamQuantity* pq = getParamQuantity();
			if (pq) {
				float svgH = sw->box.size.y > 0.f ? sw->box.size.y : box.size.y;
				float t = math::clamp(e.pos.y / svgH, 0.f, 1.f);
				int v = t < 1.f / 3.f ? 2 : (t < 2.f / 3.f ? 1 : 0);
				float oldValue = pq->getValue();
				pq->setValue((float) v);
				if (oldValue != (float) v && module) {
					history::ParamChange* h = new history::ParamChange;
					h->name = string::translate("Switch.history.move");
					h->moduleId = module->id;
					h->paramId = paramId;
					h->oldValue = oldValue;
					h->newValue = (float) v;
					APP->history->push(h);
				}
			}
			if (module)
				APP->scene->rack->touchedParam = this;
			e.consume(this);
			return;
		}
		app::SvgSwitch::onButton(e);
	}
	void onDragStart(const DragStartEvent& e) override {
		// Rack dispatches DragStart on every left press right after onButton; the stock
		// Switch::onDragStart would increment the value and undo the positional click.
		if (e.button == GLFW_MOUSE_BUTTON_LEFT)
			return;
		app::SvgSwitch::onDragStart(e);
	}
};
struct CpArtSwitch3H : app::SvgSwitch {	// horizontal 3-way (POLARITY): left/middle/right
	CpArtSwitch3H() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchLeft.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchMiddle.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchRight.svg")));
	}
};
struct CpArtSwitch2H : app::SvgSwitch {	// horizontal 2-way (logic clock RANGE): left/right
	// res/CommandPanel.svg prints ".01-.1 SEC" left of the toggle and ".1-1 SEC" right,
	// so value 0 (".01-.1 sec") = lever left, value 1 (".1-1 sec") = lever right.
	CpArtSwitch2H() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchLeft.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchRight.svg")));
	}
};

struct CpDialKnob : TenTurnKnob {	// NULL POT / pot dials (turnable dial art)
	CpDialKnob() {
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/NullPotDial.svg")));
	}
};

struct CpPotButton : app::SvgSwitch {	// per-pot on/off lamp button, latching/momentary
	CommandPanel* module = NULL;
	int pot = 0;
	CpPotButton() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/PotButton0.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/PotButton1.svg")));
	}
	void onButton(const event::Button& e) override {
		app::SvgSwitch::onButton(e);
		if (module && !module->latching[pot] && e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_RELEASE) {
			engine::ParamQuantity* pq = getParamQuantity();
			if (pq)
				pq->setValue(0.f);
		}
	}
	void appendContextMenu(ui::Menu* menu) override {
		app::SvgSwitch::appendContextMenu(menu);
		if (!module)
			return;
		menu->addChild(createCheckMenuItem("Latching (default on)", "",
			[=]() { return module->latching[pot]; },
			[=]() {
				module->latching[pot] = !module->latching[pot];
				if (!module->latching[pot]) {
					engine::ParamQuantity* pq = getParamQuantity();
					if (pq)
						pq->setValue(0.f);
				}
			}));
	}
};


struct CommandPanelWidget : ModuleWidget {
	CommandPanelWidget(CommandPanel* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/CommandPanel.svg")));
		// All positions in SVG px of res/CommandPanel.svg (sections at x 0 / 270 / 630),
		// converted with / 2.952756f.

		// ================= COMPONENT SELECTOR (offset 0) =================
		const float CS = 0.f;
		addInput(createInputCentered<BananaPort>(mm2px(Vec(CS + 20.1f, 50.3f) / 2.952756f), module, CommandPanel::IN_EH_INPUT));
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(CS + 57.3f, 50.3f) / 2.952756f), module, CommandPanel::OUT_EH_OUTPUT));
		addInput(createInputCentered<BananaPort>(mm2px(Vec(CS + 214.9f, 50.3f) / 2.952756f), module, CommandPanel::IN_AD_INPUT));
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(CS + 251.0f, 50.3f) / 2.952756f), module, CommandPanel::OUT_AD_OUTPUT));

		const float dotLx[4]  = {20.1f, 19.5f, 18.6f, 18.0f};
		const float dotLy[4]  = {83.2f, 127.9f, 172.9f, 216.7f};
		const float dotLx2[4] = {56.7f, 56.2f, 54.4f, 54.4f};
		const float btnLx[4]  = {109.4f, 108.9f, 106.6f, 106.6f};
		const float btnLy[4]  = {84.1f, 128.5f, 172.9f, 216.7f};
		const float dotRx[4]  = {214.3f, 214.3f, 214.3f, 213.4f};
		const float dotRy[4]  = {84.6f, 128.5f, 172.9f, 217.3f};
		const float dotRx2[4] = {251.0f, 249.8f, 249.8f, 249.3f};
		const float btnRx[4]  = {164.5f, 164.2f, 163.3f, 163.3f};
		const float btnRy[4]  = {84.1f, 128.5f, 172.9f, 216.7f};
		static char dotTitles[8][24];
		for (int s = 0; s < 8; s++)
			snprintf(dotTitles[s], sizeof(dotTitles[s]), "Bottle plug %c (jack pair)", CommandPanel::SLOTNAME[s]);
		for (int r = 0; r < 4; r++) {
			BottleDot* d1 = createWidget<BottleDot>(mm2px(Vec(CS + dotLx[r], dotLy[r]) / 2.952756f));
			d1->box.size = mm2px(Vec(22, 22) / 2.952756f);
			d1->box.pos = d1->box.pos.minus(d1->box.size.div(2));
			d1->module = module;
			d1->paramId = CommandPanel::CS_COMP_PARAM + 4 + r;
			d1->menuTitle = dotTitles[4 + r];
			d1->count = CommandPanel::COMP_LEN;
			addChild(d1);
			BottleDot* d2 = createWidget<BottleDot>(mm2px(Vec(CS + dotLx2[r], dotLy[r]) / 2.952756f));
			d2->box.size = mm2px(Vec(22, 22) / 2.952756f);
			d2->box.pos = d2->box.pos.minus(d2->box.size.div(2));
			d2->module = module;
			d2->paramId = CommandPanel::CS_COMP_PARAM + 4 + r;
			d2->menuTitle = dotTitles[4 + r];
			d2->count = CommandPanel::COMP_LEN;
			addChild(d2);
			addParam(createParamCentered<CpSelButton>(mm2px(Vec(CS + btnLx[r], btnLy[r]) / 2.952756f), module, CommandPanel::CS_BUTTON_PARAM + 4 + r));
			BottleDot* d3 = createWidget<BottleDot>(mm2px(Vec(CS + dotRx[r], dotRy[r]) / 2.952756f));
			d3->box.size = mm2px(Vec(22, 22) / 2.952756f);
			d3->box.pos = d3->box.pos.minus(d3->box.size.div(2));
			d3->module = module;
			d3->paramId = CommandPanel::CS_COMP_PARAM + r;
			d3->menuTitle = dotTitles[r];
			d3->count = CommandPanel::COMP_LEN;
			addChild(d3);
			BottleDot* d4 = createWidget<BottleDot>(mm2px(Vec(CS + dotRx2[r], dotRy[r]) / 2.952756f));
			d4->box.size = mm2px(Vec(22, 22) / 2.952756f);
			d4->box.pos = d4->box.pos.minus(d4->box.size.div(2));
			d4->module = module;
			d4->paramId = CommandPanel::CS_COMP_PARAM + r;
			d4->menuTitle = dotTitles[r];
			d4->count = CommandPanel::COMP_LEN;
			addChild(d4);
			addParam(createParamCentered<CpSelButton>(mm2px(Vec(CS + btnRx[r], btnRy[r]) / 2.952756f), module, CommandPanel::CS_BUTTON_PARAM + r));
		}
		CpPowerLamp* pl = createParam<CpPowerLamp>(mm2px(Vec(CS + 65.85f, 305.35f) / 2.952756f), module, CommandPanel::POWER_PARAM);
		pl->box.size = mm2px(Vec(50, 50) / 2.952756f);
		pl->box.pos = pl->box.pos.minus(pl->box.size.div(2));
		addParam(pl);
		CpFuseWidget* fw = createWidget<CpFuseWidget>(mm2px(Vec(CS + 122.9f, 297.8f) / 2.952756f));
		fw->box.size = mm2px(Vec(28, 28) / 2.952756f);
		fw->box.pos = fw->box.pos.minus(fw->box.size.div(2));
		fw->module = module;
		addChild(fw);
		addChild(createLightCentered<MediumLight<RedLight>>(mm2px(Vec(CS + 183.4f, 273.1f) / 2.952756f), module, CommandPanel::OVERLOAD_P10_LIGHT));
		addChild(createLightCentered<MediumLight<RedLight>>(mm2px(Vec(CS + 255.0f, 273.1f) / 2.952756f), module, CommandPanel::OVERLOAD_M10_LIGHT));
		const float csRefJ[3][2][2] = {
			{{183.4f, 310.4f}, {181.9f, 337.0f}},
			{{218.6f, 310.4f}, {218.6f, 336.2f}},
			{{254.4f, 310.4f}, {254.4f, 337.0f}},
		};
		for (int v = 0; v < 3; v++)
			for (int j = 0; j < 2; j++)
				addOutput(createOutputCentered<BananaPort>(mm2px(Vec(CS + csRefJ[v][j][0], csRefJ[v][j][1]) / 2.952756f), module, CommandPanel::REF_P10_OUTPUT + v * 2 + j));

		// ================= REPETITIVE OPERATION (offset 270) =================
		const float RO = 270.f;
		addParam(createParamCentered<CpArtSwitch3>(mm2px(Vec(RO + 28, 58) / 2.952756f), module, CommandPanel::MODE_PARAM));
		static const float rateX[5] = {98.f, 141.f, 183.f, 225.f, 268.f};
		for (int i = 0; i < 5; i++) {
			CpRadioToggle* b = createParamCentered<CpRadioToggle>(mm2px(Vec(RO + rateX[i], 73) / 2.952756f), module, CommandPanel::REPRATE_PARAM + i);
			b->firstParam = CommandPanel::REPRATE_PARAM;
			b->count = 5;
			addParam(b);
		}
		addParam(createParamCentered<CpArtSwitch2H>(mm2px(Vec(RO + 50, 156) / 2.952756f), module, CommandPanel::CLOCKRANGE_PARAM));
		addParam(createParamCentered<RoundHugeBlackKnob>(mm2px(Vec(RO + 48, 207) / 2.952756f), module, CommandPanel::CLOCKFREQ_PARAM));
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(RO + 50, 119) / 2.952756f), module, CommandPanel::CLOCK_OUT_OUTPUT));
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(RO + 333, 60) / 2.952756f), module, CommandPanel::SYNC_OUT_OUTPUT));
		addInput(createInputCentered<BananaPort>(mm2px(Vec(RO + 312, 121) / 2.952756f), module, CommandPanel::METER_MINUS_INPUT));
		addInput(createInputCentered<BananaPort>(mm2px(Vec(RO + 345, 121) / 2.952756f), module, CommandPanel::METER_PLUS_INPUT));
		NeedleGauge* gauge = createWidget<NeedleGauge>(mm2px(Vec(RO + 113, 126) / 2.952756f));
		gauge->box.size = mm2px(Vec(136, 81) / 2.952756f);
		if (module) {
			gauge->value = &module->meterValue;
			gauge->range = &module->meterRange;
		}
		addChild(gauge);
		static const float fnX[7] = {52.f, 95.f, 138.f, 181.f, 223.f, 266.f, 308.f};
		for (int i = 0; i < 7; i++) {
			CpRadioToggle* b = createParamCentered<CpRadioToggle>(mm2px(Vec(RO + fnX[i], 316) / 2.952756f), module, CommandPanel::METERFN_PARAM + i);
			b->firstParam = CommandPanel::METERFN_PARAM;
			b->count = 7;
			addParam(b);
		}
		addParam(createParamCentered<CpArtSwitch3H>(mm2px(Vec(RO + 311, 268) / 2.952756f), module, CommandPanel::POLARITY_PARAM));
		addParam(createParamCentered<CpDialKnob>(mm2px(Vec(RO + 312, 210) / 2.952756f), module, CommandPanel::NULLPOT_PARAM));
		ValueWindow* win = createWidget<ValueWindow>(mm2px(Vec(RO + 302, 176.5f) / 2.952756f));
		win->box.size = mm2px(Vec(20, 10) / 2.952756f);
		win->module = module;
		win->paramId = CommandPanel::NULLPOT_PARAM;
		addChild(win);

		// ================= POTENTIOMETERS (offset 630) =================
		const float PB = 630.f;
		static const float jackX[2] = {5.65f, 86.59f};	// mm (left col 16.7 px, right col 255.7 px)
		static const float topY[6]  = {22.83f, 58.04f, 93.55f, 23.64f, 59.10f, 94.21f};
		static const float midY[6]  = {32.31f, 67.80f, 102.92f, 33.02f, 68.13f, 103.63f};
		static const float botY[6]  = {41.35f, 76.51f, 111.97f, 41.72f, 77.15f, 113.02f};
		static const float knobX[6] = {31.29f, 30.92f, 30.58f, 60.47f, 60.47f, 60.14f};
		static const float knobY[6] = {32.68f, 68.13f, 103.63f, 31.97f, 68.46f, 103.63f};
		static const float winX[6] = {85.9f, 84.8f, 83.8f, 172.1f, 172.1f, 171.1f};
		static const float winY[6] = {64.0f, 168.7f, 273.5f, 61.9f, 169.7f, 273.5f};
		static const float btnX[6] = {62.6f, 63.6f, 61.6f, 212.5f, 210.5f, 210.5f};
		static const float btnY[6] = {45.1f, 149.9f, 253.6f, 45.1f, 149.9f, 255.6f};
		for (int i = 0; i < 6; i++) {
			int col = i / 3;
			float x = PB + jackX[col] * 2.952756f;
			addInput(createInputCentered<BananaPort>(mm2px(Vec(x, topY[i] * 2.952756f) / 2.952756f), module, CommandPanel::TOP_INPUT + i));
			addOutput(createOutputCentered<BananaPort>(mm2px(Vec(x, midY[i] * 2.952756f) / 2.952756f), module, CommandPanel::WIPER_OUTPUT + i));
			addInput(createInputCentered<BananaPort>(mm2px(Vec(x, botY[i] * 2.952756f) / 2.952756f), module, CommandPanel::BOT_INPUT + i));
			addParam(createParamCentered<CpDialKnob>(mm2px(Vec(PB + knobX[i] * 2.952756f, knobY[i] * 2.952756f) / 2.952756f), module, CommandPanel::POT_PARAM + i));
			CpPotButton* b = createParamCentered<CpPotButton>(mm2px(Vec(PB + btnX[i], btnY[i]) / 2.952756f), module, CommandPanel::PB_BUTTON_PARAM + i);
			b->module = module;
			b->pot = i;
			addParam(b);
			ValueWindow* w = createWidget<ValueWindow>(mm2px(Vec(PB + winX[i] - 3.5f, winY[i] - 1.f) / 2.952756f));
			w->box.size = mm2px(Vec(20, 10) / 2.952756f);
			w->module = module;
			w->paramId = CommandPanel::POT_PARAM + i;
			addChild(w);
		}
	}

	void appendContextMenu(ui::Menu* menu) override {
		CommandPanel* mod = (CommandPanel*) module;
		if (!mod)
			return;
		menu->addChild(new ui::MenuSeparator);
		menu->addChild(createMenuLabel("Power supply — 1 AMP slow-blow fuse (Table 2-1 idx 21)"));
		menu->addChild(createCheckMenuItem("Replace fuse (intact)", "",
			[mod]() { return mod->params[CommandPanel::FUSE_PARAM].getValue() < 0.5f; },
			[mod]() { mod->params[CommandPanel::FUSE_PARAM].setValue(0.f); }));
		menu->addChild(createCheckMenuItem("Blow fuse (simulate overload — ±10 V rails collapse, OVERLOAD lamps light)", "",
			[mod]() { return mod->params[CommandPanel::FUSE_PARAM].getValue() >= 0.5f; },
			[mod]() { mod->params[CommandPanel::FUSE_PARAM].setValue(1.f); }));
	}
};


Model* modelCommandPanel = createModel<CommandPanel, CommandPanelWidget>("CommandPanel");
