#pragma once
#include "plugin.hpp"
#include <vector>

// Define the expander message structure
struct TextEffects {
    bool mirrorHText = false;
    bool mirrorVText = false;
    bool randomOrderText = false;
    bool symbolsText = false;
    bool randomSymbolTrigger = false;
    bool randomLettersText = false;
    bool rotateText = false;
    bool resetTextTrigger = false;
};

struct VerticalTextModule : Module {
    enum ParamIds {
        FONT_PARAM,      // Parámetro para el knob de selección de fuente
        FONT_SIZE_PARAM, // Parámetro para el tamaño de fuente
        COLOR_PARAM,     // Nuevo parámetro para el color
        SATURATION_PARAM,  // Nuevo parámetro para saturación base
        GLOW_PARAM,      // Nuevo parámetro para el glow
        SPACING_PARAM,   // New parameter for letter spacing
        NUM_PARAMS
    };
    enum InputIds {
        COLOR_INPUT,     // entrada CV para el color
        CLOCK_INPUT,     // entrada para el clock
        FONT_SIZE_INPUT, // entrada CV para el tamaño de fuente
        GLOW_INPUT,      // nueva entrada CV para el glow
        NUM_INPUTS
    };
    enum OutputIds {
        NUM_OUTPUTS
    };
    enum LightIds {
        NUM_LIGHTS
    };

    std::string text = "Your Text Here"; // Default text
    TextField* textField = nullptr; // Pointer to the TextField widget
    
    std::vector<std::string> fontPaths;
    int currentFontIndex = 0;
    float fontSize = 14.0f;
    float colorHue = 0.0f; // Nueva variable para el color (0-1)
    float saturation = 1.0f;  // Variable para la saturación
    float currentGlow = 4.0f; // Nuevo: almacena el valor actual del glow
    float letterSpacing = 0.65f; // Default spacing factor
    dsp::SchmittTrigger clockTrigger;  // Para detectar los pulsos de clock
    bool saturated = true;    // Estado actual de saturación

    // Expander effects
    bool mirrorHText = false;
    bool mirrorVText = false;
    bool randomOrderText = false;
    bool symbolsText = false;
    bool randomLettersText = false;
    bool rotateText = false;       // NEW: For rotating text 180 degrees
    std::string originalText = ""; // Para guardar el texto original

    VerticalTextModule();
    
    void loadFonts();
    std::string getCurrentFontPath() const;
    NVGcolor getCurrentColor() const; // Nueva función para obtener el color actual

    json_t* dataToJson() override;
    void dataFromJson(json_t* rootJ) override;
    void process(const ProcessArgs& args) override;
    
    // Check for expander and get effects
    void processExpander();
    
    // Process effects from a specific expander
    void processExpanderEffects(TextEffects* effects);
};

struct VerticalTextPanel : ModuleWidget {
    VerticalTextPanel(VerticalTextModule* module);

    // Reemplazar draw con drawLayer
    void drawLayer(const DrawArgs& args, int layer) override;

    // Context menu override to add text input
    void appendContextMenu(Menu* menu) override;
};
