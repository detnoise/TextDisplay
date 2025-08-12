#include "plugin.hpp"
#include "VerticalTextModule.hpp"

struct TextExpander : Module {
    enum ParamIds { NUM_PARAMS };
    enum InputIds {
        MIRROR_H, MIRROR_V, RANDOM_ORDER, SYMBOLS,
        RANDOM_SYMBOL, RANDOM_LETTERS, ROTATE_TEXT, RESET_TEXT,
        NUM_INPUTS
    };
    enum OutputIds { NUM_OUTPUTS };
    enum LightIds {
        LH, LV, LR, LS, LRSYM, LRLTR, LRT, LRESET,
        NUM_LIGHTS
    };

    static constexpr int TOGGLE_COUNT = 7; // Cambiar de 6 a 7
    static constexpr int PULSE_START = TOGGLE_COUNT;
    static constexpr int TRIGGER_COUNT = TOGGLE_COUNT + 2;

    // Buffers para la comunicación con el expander
    TextEffects effectsBuf[2][2]; // [left/right][producer/consumer]
    
    // Triggers para detectar cambios en las entradas
    dsp::SchmittTrigger triggers[TRIGGER_COUNT];
    
    // Estado de los toggles
    bool toggleState[TOGGLE_COUNT] = {};

    TextExpander() {
        // Debug message to verify the constants
        INFO("TextExpander: TOGGLE_COUNT = %d, ROTATE_TEXT = %d", TOGGLE_COUNT, ROTATE_TEXT);
        
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configInput(MIRROR_H, "Horizontal mirror gate");
        configInput(MIRROR_V, "Vertical mirror gate");
        configInput(RANDOM_ORDER, "Random order gate");
        configInput(SYMBOLS, "Random symbols gate");
        configInput(RANDOM_SYMBOL, "Single symbol trigger");
        configInput(RANDOM_LETTERS, "Random letters gate");
        configInput(ROTATE_TEXT, "Rotate text 180° gate");
        configInput(RESET_TEXT, "Reset trigger");
        
        // Debug message to verify the input configuration
        INFO("TextExpander: ROTATE_TEXT input configured at index %d", ROTATE_TEXT);
        
        static const char* lightLabels[] = {
            "Mirror H", "Mirror V", "Random order", "Symbols",
            "Symbol rep", "Letter rep", "Rotate 180°", "Reset"
        };
        for (int i = 0; i < NUM_LIGHTS; ++i)
            configLight(i, lightLabels[i]);

        // Configurar ambos lados para expansión
        leftExpander.producerMessage = &effectsBuf[0][0];
        leftExpander.consumerMessage = &effectsBuf[0][1];
        rightExpander.producerMessage = &effectsBuf[1][0];
        rightExpander.consumerMessage = &effectsBuf[1][1];
        
        for (auto& t : triggers) t.reset();
    }

    bool processToggle(int idx) {
        float v = inputs[idx].getVoltage();
        if (inputs[idx].isConnected() && triggers[idx].process(v)) {
            toggleState[idx] = !toggleState[idx];
            INFO("Toggle %d -> %d (%.2fV)", idx, toggleState[idx], v);
        }
        return toggleState[idx];
    }

    void process(const ProcessArgs& args) override {
        // Verificar conexión a la izquierda
        bool connectedLeft = leftExpander.module && 
                            leftExpander.module->model == modelVerticalTextModule;
        
        // Verificar conexión a la derecha
        bool connectedRight = rightExpander.module && 
                             rightExpander.module->model == modelVerticalTextModule;

        // Procesar toggles
        for (int i = 0; i < TOGGLE_COUNT; ++i) {
            bool active = processToggle(i);
            lights[i].setBrightness(active);
            
            if (i == ROTATE_TEXT) {
                INFO("TextExpander: ROTATE_TEXT toggle state = %s", active ? "true" : "false");
            }
        }
        
        // Procesar pulsos
        bool symbolPulse = false;
        if (inputs[RANDOM_SYMBOL].isConnected() && triggers[PULSE_START].process(inputs[RANDOM_SYMBOL].getVoltage())) {
            symbolPulse = true;
            INFO("Symbol replace pulse");
        }
        lights[LRSYM].setBrightness(symbolPulse);

        bool resetPulse = false;
        if (inputs[RESET_TEXT].isConnected() && triggers[PULSE_START + 1].process(inputs[RESET_TEXT].getVoltage())) {
            resetPulse = true;
            INFO("Reset pulse");
        }
        lights[LRESET].setBrightness(resetPulse);

        // Inicializar los mensajes para ambos lados
        TextEffects* leftMsg = static_cast<TextEffects*>(leftExpander.producerMessage);
        TextEffects* rightMsg = static_cast<TextEffects*>(rightExpander.producerMessage);
        
        // Resetear todos los efectos en los mensajes
        if (leftMsg) {
            leftMsg->mirrorHText = false;
            leftMsg->mirrorVText = false;
            leftMsg->randomOrderText = false;
            leftMsg->symbolsText = false;
            leftMsg->randomSymbolTrigger = false;
            leftMsg->randomLettersText = false;
            leftMsg->rotateText = false;
            leftMsg->resetTextTrigger = false;
        }
        
        if (rightMsg) {
            rightMsg->mirrorHText = false;
            rightMsg->mirrorVText = false;
            rightMsg->randomOrderText = false;
            rightMsg->symbolsText = false;
            rightMsg->randomSymbolTrigger = false;
            rightMsg->randomLettersText = false;
            rightMsg->rotateText = false;
            rightMsg->resetTextTrigger = false;
        }

        // Enviar mensajes a ambos lados si están conectados
        if (connectedLeft && leftMsg) {
            leftMsg->mirrorHText = toggleState[MIRROR_H];
            leftMsg->mirrorVText = toggleState[MIRROR_V];
            leftMsg->randomOrderText = toggleState[RANDOM_ORDER];
            leftMsg->symbolsText = toggleState[SYMBOLS];
            leftMsg->randomSymbolTrigger = symbolPulse;
            leftMsg->randomLettersText = toggleState[RANDOM_LETTERS];
            leftMsg->rotateText = toggleState[ROTATE_TEXT];
            leftMsg->resetTextTrigger = resetPulse;
            
            leftExpander.requestMessageFlip();
        }
        
        if (connectedRight && rightMsg) {
            rightMsg->mirrorHText = toggleState[MIRROR_H];
            rightMsg->mirrorVText = toggleState[MIRROR_V];
            rightMsg->randomOrderText = toggleState[RANDOM_ORDER];
            rightMsg->symbolsText = toggleState[SYMBOLS];
            rightMsg->randomSymbolTrigger = symbolPulse;
            rightMsg->randomLettersText = toggleState[RANDOM_LETTERS];
            rightMsg->rotateText = toggleState[ROTATE_TEXT];
            rightMsg->resetTextTrigger = resetPulse;
            
            rightExpander.requestMessageFlip();
        }

        if (!connectedLeft && !connectedRight) {
            INFO("TextExpander: Not connected to any VerticalTextModule");
        }
    }

    void onExpanderChange(const ExpanderChangeEvent& e) override {
        // Resetear estados si no hay conexión en ningún lado
        if (!leftExpander.module && !rightExpander.module) {
            std::fill(toggleState, toggleState + TOGGLE_COUNT, false);
            for (int i = 0; i < NUM_LIGHTS; ++i)
                lights[i].setBrightness(0.f);
        }
    }
};

struct TextExpanderWidget : ModuleWidget {
    TextExpanderWidget(TextExpander* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/ExpanderPanel.svg")));
        
        // Replace existing screws with standard corner positioning
        addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH * 0.5, 0)));
        addChild(createWidget<ScrewBlack>(Vec(box.size.x - RACK_GRID_WIDTH * 1.5, 0)));
        addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH * 0.5, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        addChild(createWidget<ScrewBlack>(Vec(box.size.x - RACK_GRID_WIDTH * 1.5, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

        static constexpr float Y0 = 40.f, dy = 40.f;
        for (int i = 0; i < TextExpander::NUM_INPUTS; ++i) {
            Vec pos(30.f, Y0 + i * dy);
            if (i < TextExpander::NUM_INPUTS - 1) // last is reset
                addInput(createInputCentered<PJ301MPort>(pos, module, i));
            else
                addInput(createInputCentered<PJ301MPort>(pos, module, TextExpander::RESET_TEXT));
            addChild(createLightCentered<MediumLight<GreenLight>>(Vec(8.f, pos.y), module, i));
        }
    }
};

Model* modelTextExpander = createModel<TextExpander, TextExpanderWidget>("TextExpander");
