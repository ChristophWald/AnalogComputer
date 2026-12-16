// Analog Computer "Compumedic" — small REPETITIVE OPERATION module (5 HP), the upper row of
// the full 24 HP RepOp panel (res/RepOp.svg) resorted from left-to-right to
// top-to-bottom: MODE switch (OPERATE/HOLD/RESET), rep-rate buttons MAN/20/50/100/200 ms
// and the OSCILLOSCOPE SYNC/SWP jack. Panel: res/RepOpSmall.svg (75x380 px = 5 HP).
//
// Same behavior as the full RepOp's upper row (spec ¶3-10): MODE drives the integrators
// over the internal backplane (plugin-global MachineBus g_bus, no jack); rep-rate buttons
// cycle a 100 Hz time base divided by 4/10/20/40 (integrate X ms, reset X ms) and emit
// the scope sync pulse on the SYNC/SWP output. The logic clock and the meter section of
// the full module are not part of the upper row and stay on the full RepOp.

#include "plugin.hpp"


struct RepOpSmall : Module {
	enum ParamId {
		MODE_PARAM,		// 0=RESET 1=HOLD 2=OPERATE (CKSSThree: value 2 = upper position)
		ENUMS(REPRATE_PARAM, 5),	// MAN/20/50/100/200 ms buttons (radio), 1 = pressed
		PARAMS_LEN
	};
	enum InputId {
		INPUTS_LEN
	};
	enum OutputId {
		SYNC_OUT_OUTPUT,	// "OSCILLOSCOPE SYNC/SWP" jack
		OUTPUTS_LEN
	};
	enum LightId {
		LIGHTS_LEN
	};

	static constexpr int MODE_RESET = 0, MODE_HOLD = 1, MODE_OPERATE = 2;

	static constexpr float RESET_HOLD_TIME = 0.3f;	// how long RESET stays visible before springing back to HOLD

	float repPhase = 0.f;		// 0..1 over one rep-op cycle
	float syncPulse = 0.f;		// remaining seconds of the +10 V sync pulse
	float resetTimer = 0.f;		// remaining seconds of the momentary RESET position

	RepOpSmall() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configSwitch(MODE_PARAM, 0.f, 2.f, 2.f, "Mode", {"RESET", "HOLD", "OPERATE"});
		static const char* rateNames[5] = {"MAN", "20 ms", "50 ms", "100 ms", "200 ms"};
		for (int i = 0; i < 5; i++)
			configSwitch(REPRATE_PARAM + i, 0.f, 1.f, i == 0 ? 1.f : 0.f, "Rep rate", {rateNames[i]});
		configOutput(SYNC_OUT_OUTPUT, "Oscilloscope sync/sweep");
	}

	void process(const ProcessArgs& args) override {
		float dt = args.sampleTime;

		// --- rep-op mode bus (internal backplane to the integrators, no jack on hardware) ---
		int rate = 0;	// MAN if no rep-rate button pressed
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
			mode = MODE_HOLD;	// manual HOLD always wins — even during rep-rate cycling
		}
		else if (rate == 0) {
			mode = swMode;	// MAN: manual MODE switch
		}
		else {
			// time base 100 Hz / (4,10,20,40) (¶3-10): operate X ms, reset X ms
			static const float xms[4] = {20.f, 50.f, 100.f, 200.f};
			float period = 2.f * xms[rate - 1] / 1000.f;
			repPhase += dt / period;
			if (repPhase >= 1.f) {
				repPhase -= 1.f;
				syncPulse = 1.5f / 1000.f;	// sync pulse at each cycle start
			}
			mode = (repPhase < 0.5f) ? MODE_OPERATE : MODE_RESET;
		}
		g_bus.mode.store(mode);
		if (syncPulse > 0.f) syncPulse -= dt;
		outputs[SYNC_OUT_OUTPUT].setVoltage(syncPulse > 0.f ? 10.f : 0.f);
		outputs[SYNC_OUT_OUTPUT].setChannels(1);
	}
};


// Three-way toggle with the universal switch art (res/Switch*.svg) as frames
// (same art as on the full RepOp). Stock Rack switches just cycle up on every click;
// this one is position-sensitive instead: click the upper third of the switch to go
// up (OPERATE), the lower third to go down (RESET), the middle third for HOLD —
// from HOLD (middle) you pick the direction directly by where you click. RESET is
// momentary: after a down-click the switch springs back to HOLD by itself.
struct SmallArtSwitch3 : app::SvgSwitch {
	SmallArtSwitch3() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchDown.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchMiddle.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchUp.svg")));
	}
	void onButton(const event::Button& e) override {
		if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT && (e.mods & RACK_MOD_MASK) == 0) {
			// map the click position inside the switch SVG to a switch position:
			// top third = up (2), middle third = middle (1), bottom third = down (0)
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
		// Swallow it — the value was already set from the click position in onButton.
		if (e.button == GLFW_MOUSE_BUTTON_LEFT)
			return;
		app::SvgSwitch::onDragStart(e);
	}
};

// Latching pushbutton with the Meter's black button art (res/MeterButton*.svg, 33x19,
// matching the printed button rects) + radio behavior: turning one on clears its siblings
// (same widget as on the full RepOp).
struct SmallRadioToggle : app::SvgSwitch {
	int firstParam = 0;
	int count = 0;
	SmallRadioToggle() {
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

struct RepOpSmallWidget : ModuleWidget {
	RepOpSmallWidget(RepOpSmall* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/RepOpSmall.svg")));

		// Widget positions in mm = SVG px / 2.952756 — keep in sync with res/RepOpSmall.svg.
		// Upper row of res/RepOp.svg resorted left-to-right -> top-to-bottom:
		// MODE switch (SVG 50,72), "MODE" printed above it, OPERATE/HOLD/RESET labels left of it
		addParam(createParamCentered<SmallArtSwitch3>(mm2px(Vec(50, 72) / 2.952756f), module, RepOpSmall::MODE_PARAM));

		// rep-rate buttons MAN/20/50/100/200 ms (SVG y 118/160/202/244/286, centered x 37.5)
		static const float rateY[5] = {118.f, 160.f, 202.f, 244.f, 286.f};
		for (int i = 0; i < 5; i++) {
			SmallRadioToggle* b = createParamCentered<SmallRadioToggle>(mm2px(Vec(37.5f, rateY[i]) / 2.952756f), module, RepOpSmall::REPRATE_PARAM + i);
			b->firstParam = RepOpSmall::REPRATE_PARAM;
			b->count = 5;
			addParam(b);
		}

		// OSCILLOSCOPE SYNC/SWP jack (SVG 37.5,344)
		addOutput(createOutputCentered<BananaPort>(mm2px(Vec(37.5f, 344.f) / 2.952756f), module, RepOpSmall::SYNC_OUT_OUTPUT));
	}
};


Model* modelRepOpSmall = createModel<RepOpSmall, RepOpSmallWidget>("RepOpSmall");
