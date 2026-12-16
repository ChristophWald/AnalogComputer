// Analog Computer "Compumedic" — standalone METER module (the meter section of the 07
// control panel as its own card). Spec: docs/modules/07-rep-op.md (¶3-11, Table 2-1
// idx 9/12/13/16), panel art: res/Meter.svg (240x380 px = 16 HP) — the meter window and
// NULL POT dial are the ORIGINAL artwork lifted from the RepOp master (svg/RepOp.svg).
//
// Layout (Inkscape-edited res/Meter.svg): original METER FUNCTION inscription on top,
// original needle meter (black frame) at top; below it three groups — METER -/+ jacks at
// bottom-left under the METER inscription (no ground jack/symbol — Rack inputs are
// ground-referenced implicitly), the NULL POT dial (original art, index window) at
// bottom-center, and the two switches stacked at bottom-right (POLARITY +/- — no OPEN
// position — above the NULL POT switch); lower row the original voltage buttons
// (.15/.5/1.5/5/15 V — no NULL VM / NULL POT buttons).
//
// Behavior: diff = V+ - V-. Voltage-button row = conventional voltmeter on the selected
// range. NULL POT switch on = null voltmeter: needle shows diff - nullpot*polarity,
// full scale 10 V; null the needle and read the value on the NULL POT window.

#include "plugin.hpp"


struct Meter : Module {
	enum ParamId {
		ENUMS(FN_PARAM, 5),	// .15/.5/1.5/5/15 V buttons (radio), 1 = pressed
		NULLPOTSW_PARAM,	// 0 = OFF (voltmeter), 1 = ON (null voltmeter) — same radio
							// group as the voltage buttons (like METER FUNCTION on the 07)
		POLARITY_PARAM,		// 0 = "-", 1 = "+" (no OPEN position)
		NULLPOT_PARAM,		// 0..10 V, 10-turn (1 turn = 1 V), index window readout
		PARAMS_LEN
	};
	enum InputId {
		METER_PLUS_INPUT,	// SVG 29.80,242.16
		METER_MINUS_INPUT,	// SVG 29.80,275.16
		INPUTS_LEN
	};
	enum OutputId {
		OUTPUTS_LEN
	};
	enum LightId {
		LIGHTS_LEN
	};

	// state read by the gauge widget
	float meterValue = 0.f;		// what the needle shows
	float meterRange = 15.f;

	Meter() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		static const char* fnNames[5] = {".15V", ".5V", "1.5V", "5V", "15V"};
		for (int i = 0; i < 5; i++)
			configSwitch(FN_PARAM + i, 0.f, 1.f, i == 4 ? 1.f : 0.f, "Meter function", {fnNames[i]});
		configSwitch(NULLPOTSW_PARAM, 0.f, 1.f, 0.f, "Null pot", {"OFF", "ON"});
		configSwitch(POLARITY_PARAM, 0.f, 1.f, 1.f, "Polarity", {"-", "+"});
		configParam(NULLPOT_PARAM, 0.f, 10.f, 5.f, "NULL POT", " V");
		configInput(METER_PLUS_INPUT, "Meter +");
		configInput(METER_MINUS_INPUT, "Meter -");
	}

	void process(const ProcessArgs& args) override {
		float vp = inputs[METER_PLUS_INPUT].getVoltageSum();
		float vm = inputs[METER_MINUS_INPUT].getVoltageSum();
		float diff = vp - vm;	// differential meter input

		float nullpot = params[NULLPOT_PARAM].getValue();
		int polSign = params[POLARITY_PARAM].getValue() > 0.5f ? 1 : -1;	// + / -

		if (params[NULLPOTSW_PARAM].getValue() > 0.5f) {
			// null voltmeter: needle shows diff minus the NULL POT reference
			meterRange = 10.f;
			meterValue = diff - nullpot * polSign;
		}
		else {
			// conventional voltmeter on the selected range
			int fn = 4;	// default 15V
			for (int i = 0; i < 5; i++)
				if (params[FN_PARAM + i].getValue() > 0.5f)
					fn = i;
			static const float* ranges = METER_RANGES;
			meterRange = ranges[fn];
			meterValue = diff;
		}
	}
};


// NULL POT dial knob: the original dial art as the knob face. Still a 10-turn
// TenTurnKnob — the rotation/winding logic lives in the widget class, the SVG is
// only the face, so it turns exactly as before.
struct DialKnob : TenTurnKnob {
	DialKnob() {
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/NullPotDial.svg")));
	}
};

// Toggle switch with the universal switch art (res/Switch*.svg) as its frames
// (pointer right = off, pointer left = on) instead of the standard VCV CKSS
// graphic drawn over the panel art.
struct ArtSwitch : app::SvgSwitch {
	ArtSwitch() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchRight.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/SwitchLeft.svg")));
	}
};

// Pushbutton with the ORIGINAL rectangular button art (black frame, lit top edge =
// released, lit bottom edge = pressed) instead of the standard VCV CKSS graphic.
struct ArtButton : app::SvgSwitch {
	ArtButton() {
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/MeterButton0.svg")));
		addFrame(Svg::load(asset::plugin(pluginInstance, "res/MeterButton1.svg")));
	}
};

// Radio behavior shared by the voltage buttons and the NULL POT switch (one radio
// group, like the METER FUNCTION buttons on the 07 panel: NULL VM / NULL POT excluded
// the ranges): turning one on clears its siblings.
template <typename Base>
struct RadioMixin : Base {
	int firstParam = 0;
	int count = 0;
	void onChange(const rack::widget::Widget::ChangeEvent& e) override {
		Base::onChange(e);
		engine::ParamQuantity* pq = this->getParamQuantity();
		if (pq && this->module && pq->getValue() > 0.5f) {
			for (int i = 0; i < count; i++) {
				int id = firstParam + i;
				if (id != this->paramId)
					this->module->params[id].setValue(0.f);
			}
		}
	}
};

using MeterRadioButton = RadioMixin<ArtButton>;	// voltage buttons
using MeterRadioToggle = RadioMixin<ArtSwitch>;	// NULL POT switch


struct MeterWidget : ModuleWidget {
	MeterWidget(Meter* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Meter.svg")));

		// Widget positions in mm = SVG px / 2.952756 — keep in sync with res/Meter.svg.
		// Panel is 15 HP (225 px): printed art is squished horizontally by 15/16, so all
		// widget x anchors are the original 16 HP coordinates * 0.9375 (element sizes unchanged).
		static constexpr float SQ = 0.9375f;	// 225/240 horizontal squish

		// needle gauge over the original meter window (Inkscape edit: SVG 46.8,58.1 136x81)
		NeedleGauge* gauge = createWidget<NeedleGauge>(mm2px(Vec(46.8f * SQ, 58.1f) / 2.952756f));
		gauge->box.size = mm2px(Vec(136 * SQ, 81) / 2.952756f);
		// NB: the module browser creates preview widgets with module = NULL
		if (module) {
			gauge->value = &module->meterValue;
			gauge->range = &module->meterRange;
		}
		addChild(gauge);

		// METER +/− jacks stacked at bottom-left under the METER inscription
		// (+ above −, SVG 29.80,242.16 / 29.80,275.16) — no ground jack
		addInput(createInputCentered<BananaPort>(mm2px(Vec(29.80f * SQ, 242.16f) / 2.952756f), module, Meter::METER_PLUS_INPUT));
		addInput(createInputCentered<BananaPort>(mm2px(Vec(29.80f * SQ, 275.16f) / 2.952756f), module, Meter::METER_MINUS_INPUT));

		// NULL POT dial bottom-center (SVG 116.40,256.95) + index window, sized like
		// the PotBank dials: 20x10 window centered on the printed 13x8 art rect
		// (SVG 109.90,224.45) -> widget at art+(-3.5,-1) = SVG 106.40,223.45
		addParam(createParamCentered<DialKnob>(mm2px(Vec(116.40f * SQ, 256.95f) / 2.952756f), module, Meter::NULLPOT_PARAM));
		ValueWindow* win = createWidget<ValueWindow>(mm2px(Vec(106.40f * SQ, 223.45f) / 2.952756f));
		win->box.size = mm2px(Vec(20 * SQ, 10) / 2.952756f);
		win->module = module;
		win->paramId = Meter::NULLPOT_PARAM;
		addChild(win);

		// two controls stacked at bottom-right: POLARITY +/- toggle (SVG 206.88,241.23),
		// NULL POT button (SVG 206.75,270.57)
		addParam(createParamCentered<ArtSwitch>(mm2px(Vec(206.88f * SQ, 241.23f) / 2.952756f), module, Meter::POLARITY_PARAM));
		// NULL POT button (voltage-button art), part of the same radio group (FN_PARAM..FN_PARAM+5)
		MeterRadioButton* nsw = createParamCentered<MeterRadioButton>(mm2px(Vec(206.75f * SQ, 270.57f) / 2.952756f), module, Meter::NULLPOTSW_PARAM);
		nsw->firstParam = Meter::FN_PARAM;
		nsw->count = 6;
		addParam(nsw);

		// lower row: original RepOp voltage buttons (SVG y 300.5..319.5, centers x 35/78/121/163/206)
		static const float fnX[5] = {35.f * SQ, 78.f * SQ, 121.f * SQ, 163.f * SQ, 206.f * SQ};
		for (int i = 0; i < 5; i++) {
			MeterRadioButton* b = createParamCentered<MeterRadioButton>(mm2px(Vec(fnX[i], 310) / 2.952756f), module, Meter::FN_PARAM + i);
			b->firstParam = Meter::FN_PARAM;
			b->count = 6;	// includes NULLPOTSW_PARAM: ranges and null-pot mode exclude each other
			addParam(b);
		}
	}
};


Model* modelMeter = createModel<Meter, MeterWidget>("Meter");
