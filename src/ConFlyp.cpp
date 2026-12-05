#include "plugin.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

struct ConFlyp : Module {
	static constexpr int CONTEXT_COUNT = 16;
	static constexpr int MAPPINGS_PER_CONTEXT = 4;

	enum ParamId {
		CONTEXT_PARAM,
		ACTIVE_CONTEXT_PARAM,
		MAPPING_PARAM,
		ASSIGN_PARAM,
		CONFIRM_PARAM,
		CANCEL_PARAM,
		MAPPING_ENABLED_PARAM,
		MESSAGE_TYPE_PARAM,
		MIDI_CHANNEL_PARAM,
		MIDI_NUMBER_PARAM,
		MIN_PARAM,
		MAX_PARAM,
		SLEW_PARAM,
		STATUS_PARAM,
		PARAMS_LEN
	};
	enum InputId { INPUTS_LEN };
	enum OutputId { OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	enum MessageType {
		MESSAGE_CC = 0,
		MESSAGE_NOTE = 1,
		MESSAGE_PITCH_BEND = 2,
		MESSAGE_PROGRAM_CHANGE = 3,
		MESSAGE_TYPE_LEN = 4
	};

	struct MidiBinding {
		std::string deviceName;
		int driverId = -1;
		int deviceId = -1;
		int channel = 0; // 0 omni, 1-16
		MessageType type = MESSAGE_CC;
		int number = 0;
	};

	struct Mapping {
		bool enabled = true;
		bool hasTarget = false;
		int64_t targetModuleId = -1;
		int targetParamId = -1;
		std::string targetModuleName;
		std::string targetParamName;
		MidiBinding midi;
		float minValue = 0.f;
		float maxValue = 1.f;
		float slewMs = 0.f;
	};

	struct Context {
		std::string name;
		bool enabled = true;
		std::array<Mapping, MAPPINGS_PER_CONTEXT> mappings{};
		MidiBinding switchTrigger;
		bool hasSwitchTrigger = false;
	};

	struct ContextParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			int v = (int) std::round(getValue()) + 1;
			return string::f("Context %d", clamp(v, 1, CONTEXT_COUNT));
		}
	};
	struct ActiveContextParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			int v = (int) std::round(getValue()) + 1;
			return string::f("Active context %d", clamp(v, 1, CONTEXT_COUNT));
		}
	};
	struct MappingParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			int v = (int) std::round(getValue()) + 1;
			return string::f("Mapping %d", clamp(v, 1, MAPPINGS_PER_CONTEXT));
		}
	};
	struct StatusParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<ConFlyp*>(module);
			return m ? m->statusText : "Idle";
		}
	};

	std::array<Context, CONTEXT_COUNT> contexts{};
	std::string statusText = "Idle";
	std::string mappedTargetText = "Empty";
	std::string lastMidiValueText = "None";
	int activeContext = 0;

	ConFlyp() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam<ContextParamQuantity>(CONTEXT_PARAM, 0.f, CONTEXT_COUNT - 1, 0.f, "Context");
		paramQuantities[CONTEXT_PARAM]->snapEnabled = true;
		configParam<ActiveContextParamQuantity>(ACTIVE_CONTEXT_PARAM, 0.f, CONTEXT_COUNT - 1, 0.f, "Active context");
		paramQuantities[ACTIVE_CONTEXT_PARAM]->snapEnabled = true;
		configParam<MappingParamQuantity>(MAPPING_PARAM, 0.f, MAPPINGS_PER_CONTEXT - 1, 0.f, "Mapping");
		paramQuantities[MAPPING_PARAM]->snapEnabled = true;
		configButton(ASSIGN_PARAM, "Assign to context");
		configButton(CONFIRM_PARAM, "Confirm assignments");
		configButton(CANCEL_PARAM, "Cancel assignments");
		configSwitch(MAPPING_ENABLED_PARAM, 0.f, 1.f, 1.f, "Mapping enabled", {"Off", "On"});
		configSwitch(MESSAGE_TYPE_PARAM, 0.f, MESSAGE_TYPE_LEN - 1, 0.f, "MIDI message type", {"CC", "Note", "Pitch Bend", "Program Change"});
		paramQuantities[MESSAGE_TYPE_PARAM]->snapEnabled = true;
		configParam(MIDI_CHANNEL_PARAM, 0.f, 16.f, 0.f, "MIDI channel");
		paramQuantities[MIDI_CHANNEL_PARAM]->snapEnabled = true;
		configParam(MIDI_NUMBER_PARAM, 0.f, 127.f, 0.f, "MIDI number");
		paramQuantities[MIDI_NUMBER_PARAM]->snapEnabled = true;
		configParam(MIN_PARAM, 0.f, 1.f, 0.f, "Minimum", "%", 0.f, 100.f);
		configParam(MAX_PARAM, 0.f, 1.f, 1.f, "Maximum", "%", 0.f, 100.f);
		configParam(SLEW_PARAM, 0.f, 2.f, 0.f, "Slew", " ms", 0.f, 1000.f);
		configParam<StatusParamQuantity>(STATUS_PARAM, 0.f, 31.f, 0.f, "Status");
		paramQuantities[STATUS_PARAM]->snapEnabled = true;

		for (int i = 0; i < CONTEXT_COUNT; i++)
			contexts[i].name = string::f("Context %d", i + 1);
	}

	int selectedContext() {
		return clamp((int) std::round(params[CONTEXT_PARAM].getValue()), 0, CONTEXT_COUNT - 1);
	}
	int selectedMapping() {
		return clamp((int) std::round(params[MAPPING_PARAM].getValue()), 0, MAPPINGS_PER_CONTEXT - 1);
	}

	void setStatus(const std::string& s) {
		if (statusText == s) return;
		statusText = s;
		float v = params[STATUS_PARAM].getValue();
		v += 1.f; if (v > 31.f) v = 0.f;
		params[STATUS_PARAM].setValue(v);
	}

	void process(const ProcessArgs& args) override {
		(void) args;
		// Skeleton: behavior implemented in next phases.
	}
};

struct ConFlypWidget : ModuleWidget {
	ConFlypWidget(ConFlyp* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/ConFlyp.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		float x = 20.f;
		addParam(createParamCentered<RoundBlackKnob>(Vec(x, 40.f), module, ConFlyp::CONTEXT_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 30.f, 40.f), module, ConFlyp::ACTIVE_CONTEXT_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 60.f, 40.f), module, ConFlyp::MAPPING_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 90.f, 40.f), module, ConFlyp::STATUS_PARAM));

		addParam(createParamCentered<VCVButton>(Vec(x, 70.f), module, ConFlyp::ASSIGN_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(x + 30.f, 70.f), module, ConFlyp::CONFIRM_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(x + 60.f, 70.f), module, ConFlyp::CANCEL_PARAM));

		addParam(createParamCentered<CKSS>(Vec(x, 100.f), module, ConFlyp::MAPPING_ENABLED_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 30.f, 100.f), module, ConFlyp::MESSAGE_TYPE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 60.f, 100.f), module, ConFlyp::MIDI_CHANNEL_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 90.f, 100.f), module, ConFlyp::MIDI_NUMBER_PARAM));

		addParam(createParamCentered<RoundBlackKnob>(Vec(x, 130.f), module, ConFlyp::MIN_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 30.f, 130.f), module, ConFlyp::MAX_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x + 60.f, 130.f), module, ConFlyp::SLEW_PARAM));
	}
};

Model* modelConFlyp = createModel<ConFlyp, ConFlypWidget>("ConFlyp");
