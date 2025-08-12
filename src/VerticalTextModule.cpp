#include "VerticalTextModule.hpp"
#include "dsp/digital.hpp"
#include <dirent.h>
#include <algorithm>
#include <random>

// Define a custom TextField that overrides onChange
struct CustomTextField : TextField {
    VerticalTextModule* module;

    CustomTextField(VerticalTextModule* module) {
        this->module = module;
        box.size = rack::math::Vec(100, 20);  
        multiline = false;
        placeholder = "Enter text...";
    }

    void onChange(const ChangeEvent& e) override {
        if (module) {
            module->text = getText();
        }
        TextField::onChange(e); // Call parent class onChange
    }
};

// Define a custom menu item for text input
struct TextMenuItem : MenuItem {
    VerticalTextModule* module;
    TextField* textField;

    TextMenuItem(VerticalTextModule* module, TextField* textField) {
        this->module = module;
        this->textField = textField;
        this->text = "Edit Text"; // Label for the menu item
    }

    void onAction(const event::Action& e) override {
        if (textField) {
            // Asegurar que el TextField esté visible y seleccionado
            textField->visible = true;
            APP->event->setSelectedWidget(textField);
            
            // Seleccionar todo el texto actual para fácil edición
            textField->selectAll();
        }
    }
};


// --- VerticalTextModule Implementation ---

void VerticalTextModule::loadFonts() {
    fontPaths.clear();
    std::string fontsPath = asset::plugin(pluginInstance, "res/fonts");
    
    DIR* dir = opendir(fontsPath.c_str());
    if (dir) {
        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr) {
            std::string filename = ent->d_name;
            // Verificar si el archivo termina en .ttf
            if (filename.length() > 4 &&  
                filename.substr(filename.length() - 4) == ".ttf") {
                fontPaths.push_back(filename);
            }
        }
        closedir(dir);
    }
    
    // Ordenar los nombres de las fuentes
    std::sort(fontPaths.begin(), fontPaths.end());
}

std::string VerticalTextModule::getCurrentFontPath() const {
    if (fontPaths.empty()) return "";
    return asset::plugin(pluginInstance, "res/fonts/" + fontPaths[currentFontIndex]);
}

VerticalTextModule::VerticalTextModule() {
    config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
    
    loadFonts();
    
    // Configurar el knob de selección de fuente
    configParam(FONT_PARAM, 
               0.0f,                    // valor mínimo
               fontPaths.size() - 1,    // valor máximo
               0.0f,                    // valor default
               "Font Selection"         // nombre del parámetro
    );
    
    // Configurar el knob de tamaño de fuente
    configParam(FONT_SIZE_PARAM,
               8.0f,     // valor mínimo (8pt)
               76.0f,    // valor máximo (76pt)
               14.0f,    // valor default (14pt)
               "Font Size",
               " pt"     // unidad
    );
    // Configurar la entrada CV de tamaño de fuente
    configInput(FONT_SIZE_INPUT, "Font Size CV");

    // Configurar el knob de color
    configParam(COLOR_PARAM,
               0.0f,    // valor mínimo
               1.0f,    // valor máximo
               0.0f,    // valor default
               "Text Color Hue"
    );
    
    // Configurar la entrada CV de color
    configInput(COLOR_INPUT, "Color CV");
    
    // Configurar el knob de saturación
    configParam(SATURATION_PARAM,
               0.0f,    // valor mínimo
               2.0f,    // valor máximo
               1.0f,    // valor default
               "Color Saturation"
    );
    
    // Configurar la entrada de clock
    configInput(CLOCK_INPUT, "Clock Input");

    // Configurar el knob de glow (actualizado para nuevo comportamiento)
    configParam(GLOW_PARAM,
               0.0f,    // valor mínimo
               15.0f,   // valor máximo
               15.0f,   // valor default (máximo para permitir rango completo)
               "Glow Amount"  // nombre actualizado
    );
    
    // Configurar la entrada CV de glow
    configInput(GLOW_INPUT, "Glow CV");

    // Configure the spacing knob
    configParam(SPACING_PARAM,
               0.4f,     // minimum value (compressed)
               1.2f,     // maximum value (expanded)
               0.65f,    // default value
               "Letter Spacing",
               "x"       // unit
    );
    
    textField = new CustomTextField(this);
    textField->setText(text);
}

void VerticalTextModule::process(const ProcessArgs& args) {
    if (!fontPaths.empty()) {
        currentFontIndex = static_cast<int>(params[FONT_PARAM].getValue());
    }
    
    // Procesar tamaño de fuente con CV
    float baseFontSize = params[FONT_SIZE_PARAM].getValue();
    float fontSizeCV = inputs[FONT_SIZE_INPUT].isConnected() ? 
                      inputs[FONT_SIZE_INPUT].getVoltage() * 5.0f : 0.0f;
    
    // Actualizar el límite superior a 76.0f
    fontSize = clamp(baseFontSize + fontSizeCV, 8.0f, 76.0f);
    
    // Procesar el color
    float colorCV = inputs[COLOR_INPUT].getVoltage() / 10.0f; // Normalizar voltaje a 0-1
    colorHue = params[COLOR_PARAM].getValue() + colorCV;
    colorHue = fmodf(colorHue, 1.0f); // Mantener el valor entre 0-1

    // Procesar la saturación
    float baseSaturation = params[SATURATION_PARAM].getValue();
    
    // Detectar pulsos de clock
    if (clockTrigger.process(inputs[CLOCK_INPUT].getVoltage())) {
        saturated = !saturated;  // Alternar entre saturado y desaturado
    }
    
    // Aplicar la saturación según el estado
    saturation = saturated ? baseSaturation : 0.0f;

    // Procesar el glow con CV (modificado para comportamiento consistente)
    float glowAmount = params[GLOW_PARAM].getValue();
    float glowCV = 0.0f;
    
    if (inputs[GLOW_INPUT].isConnected()) {
        // Convertir el voltaje de entrada (±5V) a un valor normalizado (0-1)
        glowCV = (inputs[GLOW_INPUT].getVoltage() + 5.0f) / 10.0f;
        // Aplicar el knob como multiplicador del efecto CV
        glowCV *= glowAmount;
    } else {
        glowCV = glowAmount;
    }
    
    // Limitar el rango final del glow
    float finalGlow = clamp(glowCV, 0.0f, 15.0f);
    currentGlow = finalGlow; // Almacenar para uso en el renderizado

    // Process letter spacing
    letterSpacing = params[SPACING_PARAM].getValue();

    // Process expander effects
    processExpander();
}

void VerticalTextModule::processExpander() {
    // Variables para almacenar efectos de ambos lados
    bool leftEffects = false;
    bool rightEffects = false;
    TextEffects* leftMsg = nullptr;
    TextEffects* rightMsg = nullptr;
    
    // Verificar expander a la izquierda
    Module* leftModule = getLeftExpander().module;
    if (leftModule && leftModule->model == modelTextExpander) {
        leftEffects = true;
        leftMsg = (TextEffects*)leftModule->getRightExpander().consumerMessage;
    }
    
    // Verificar expander a la derecha
    Module* rightModule = getRightExpander().module;
    if (rightModule && rightModule->model == modelTextExpander) {
        rightEffects = true;
        rightMsg = (TextEffects*)rightModule->getLeftExpander().consumerMessage;
    }
    
    // Si no hay expansores conectados, resetear efectos
    if (!leftEffects && !rightEffects) {
        // Reset effects if no expander is connected
        mirrorHText = false;
        mirrorVText = false;
        
        // Reset text effects only if we have original text saved
        if ((randomOrderText || symbolsText || randomLettersText || rotateText) && !originalText.empty()) {
            text = originalText;
            if (textField) {
                textField->setText(text);
            }
            INFO("VerticalTextModule: No expanders connected, restored original text");
        }
        randomOrderText = false;
        symbolsText = false;
        randomLettersText = false;
        rotateText = false;
        originalText = "";
        return;
    }
    
    // Resetear los estados de efectos al inicio de cada ciclo
    mirrorHText = false;
    mirrorVText = false;
    bool prevRandomOrder = randomOrderText;
    bool prevSymbols = symbolsText;
    bool prevRandomLetters = randomLettersText;
    bool prevRotate = rotateText;
    
    // Procesar efectos del expander izquierdo si está conectado
    if (leftEffects && leftMsg) {
        processExpanderEffects(leftMsg);
    }
    
    // Procesar efectos del expander derecho si está conectado
    if (rightEffects && rightMsg) {
        processExpanderEffects(rightMsg);
    }
    
    // Verificar si todos los efectos se han desactivado para restaurar el texto original
    if (prevRandomOrder && !randomOrderText && 
        prevSymbols && !symbolsText && 
        prevRandomLetters && !randomLettersText && 
        prevRotate && !rotateText && 
        !originalText.empty()) {
        text = originalText;
        originalText = "";
        if (textField) {
            textField->setText(text);
        }
        INFO("VerticalTextModule: All effects deactivated, restored original text");
    }
}

// Nuevo método para procesar los efectos de un expander
void VerticalTextModule::processExpanderEffects(TextEffects* effects) {
    if (!effects) return;
    
    // Process reset text trigger first
    if (effects->resetTextTrigger) {
        // Si hay texto original guardado, restaurarlo
        if (!originalText.empty()) {
            text = originalText;
            if (textField) {
                textField->setText(text);
            }
            INFO("VerticalTextModule: Text reset to original");
        } else {
            // Si no hay texto original, guardar el texto actual como original
            originalText = text;
            INFO("VerticalTextModule: Saved current text as original: %s", text.c_str());
        }
    }
    
    // Guardar el texto actual como original si es la primera vez que se activa un efecto
    if ((effects->rotateText || effects->randomOrderText || effects->symbolsText || 
         effects->randomLettersText) && originalText.empty()) {
        originalText = text;
        INFO("VerticalTextModule: Saved original text: %s", originalText.c_str());
    }
    
    // Apply mirror effects
    mirrorHText |= effects->mirrorHText;
    mirrorVText |= effects->mirrorVText;
    
    // Debug message for rotate text effect
    if (effects->rotateText) {
        INFO("VerticalTextModule: Rotate text effect = true");
    }
    
    // Apply rotate text effect (180 degrees rotation)
    if (effects->rotateText && !rotateText) {
        std::string rotatedText = text;
        std::reverse(rotatedText.begin(), rotatedText.end());
        text = rotatedText;
        
        if (textField) {
            textField->setText(text);
        }
        
        rotateText = true;
        INFO("VerticalTextModule: Text rotation effect activated. New text: %s", text.c_str());
    }
    else if (!effects->rotateText && rotateText) {
        // Si se desactiva el efecto, restaurar texto original
        if (!originalText.empty() && !effects->randomOrderText && 
            !effects->symbolsText && !effects->randomLettersText) {
            text = originalText;
            originalText = ""; // Limpiar el texto original
            if (textField) {
                textField->setText(text);
            }
            INFO("VerticalTextModule: Text rotation effect deactivated. Restored text: %s", text.c_str());
        }
        rotateText = false;
    }
    
    // Apply random order effect
    if (effects->randomOrderText && !randomOrderText) {
        // Si se activa el efecto, guardar texto original y randomizar
        if (originalText.empty()) originalText = text;
        std::string randomText = text;
        std::random_shuffle(randomText.begin(), randomText.end());
        text = randomText;
        if (textField) {
            textField->setText(text);
        }
        randomOrderText = true;
    } 
    else if (!effects->randomOrderText && randomOrderText && 
            !effects->symbolsText && !effects->randomLettersText) {
        // Si se desactiva el efecto y no hay otros efectos activos, restaurar texto original
        if (!originalText.empty()) {
            text = originalText;
            originalText = "";
            if (textField) {
                textField->setText(text);
            }
        }
        randomOrderText = false;
    }
    
    // Apply random symbols effect
    if (effects->symbolsText && !symbolsText) {
        // Si se activa el efecto, guardar texto original y reemplazar con símbolos
        if (originalText.empty()) originalText = text;
        std::string symbolText = text;
        const std::string symbols = "!@#$%^&*()_+-=[]{}|;:,.<>?/~`";
        std::random_device rd;
        std::mt19937 g(rd());
        for (char& c : symbolText) {
            if (std::isalpha(c) || std::isdigit(c)) {
                c = symbols[g() % symbols.size()];
            }
        }
        text = symbolText;
        if (textField) {
            textField->setText(text);
        }
        symbolsText = true;
    }
    else if (!effects->symbolsText && symbolsText && 
            !effects->randomOrderText && !effects->randomLettersText) {
        // Si se desactiva el efecto y no hay otros efectos activos, restaurar texto original
        if (!originalText.empty()) {
            text = originalText;
            originalText = "";
            if (textField) {
                textField->setText(text);
            }
        }
        symbolsText = false;
    }
    
    // Apply random letters effect
    if (effects->randomLettersText && !randomLettersText) {
        // Si se activa el efecto, guardar texto original y reemplazar con letras aleatorias
        if (originalText.empty()) originalText = text;
        std::string randomLetters = text;
        const std::string letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
        std::random_device rd;
        std::mt19937 g(rd());
        for (char& c : randomLetters) {
            if (std::isalpha(c) || std::isdigit(c)) {
                // Mantener mayúsculas como mayúsculas y minúsculas como minúsculas
                if (std::isupper(c)) {
                    c = std::toupper(letters[g() % 26]); // Solo letras mayúsculas (0-25)
                } 
                else if (std::islower(c)) {
                    c = std::tolower(letters[26 + (g() % 26)]); // Solo letras minúsculas (26-51)
                }
                else if (std::isdigit(c)) {
                    c = letters[52 + (g() % 10)]; // Solo dígitos (52-61)
                }
            }
        }
        text = randomLetters;
        if (textField) {
            textField->setText(text);
        }
        randomLettersText = true;
    }
    else if (!effects->randomLettersText && randomLettersText && 
            !effects->randomOrderText && !effects->symbolsText) {
        // Si se desactiva el efecto y no hay otros efectos activos, restaurar texto original
        if (!originalText.empty()) {
            text = originalText;
            originalText = "";
            if (textField) {
                textField->setText(text);
            }
        }
        randomLettersText = false;
    }
    
    // Apply random single symbol or letter replacement effect (trigger-based)
    if (effects->randomSymbolTrigger && !text.empty()) {
        // Guardar texto original si no está guardado y no hay otros efectos activos
        if (originalText.empty() && !randomOrderText && !symbolsText && !randomLettersText) {
            originalText = text;
        }
        
        // Reemplazar un carácter aleatorio
        std::string currentText = text;
        std::random_device rd;
        std::mt19937 g(rd());
        
        // Encontrar caracteres alfanuméricos para reemplazar
        std::vector<size_t> replaceablePositions;
        for (size_t i = 0; i < currentText.length(); i++) {
            if (std::isalpha(currentText[i]) || std::isdigit(currentText[i])) {
                replaceablePositions.push_back(i);
            }
        }
        
        // Reemplazar un carácter aleatorio si hay alguno disponible
        if (!replaceablePositions.empty()) {
            size_t pos = replaceablePositions[g() % replaceablePositions.size()];
            
            // Decidir si reemplazar con símbolo o letra aleatoria (50% de probabilidad para cada uno)
            bool useSymbol = (g() % 2) == 0;
            
            if (useSymbol) {
                // Reemplazar con símbolo aleatorio
                const std::string symbols = "!@#$%^&*()_+-=[]{}|;:,.<>?/~`";
                currentText[pos] = symbols[g() % symbols.size()];
            } else {
                // Reemplazar con letra aleatoria del mismo tipo
                const std::string upperLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
                const std::string lowerLetters = "abcdefghijklmnopqrstuvwxyz";
                const std::string digits = "0123456789";
                
                if (std::isupper(currentText[pos])) {
                    currentText[pos] = upperLetters[g() % upperLetters.size()];
                } else if (std::islower(currentText[pos])) {
                    currentText[pos] = lowerLetters[g() % lowerLetters.size()];
                } else if (std::isdigit(currentText[pos])) {
                    currentText[pos] = digits[g() % digits.size()];
                }
            }
            
            text = currentText;
            if (textField) {
                textField->setText(text);
            }
        }
    }
}

NVGcolor VerticalTextModule::getCurrentColor() const {
    return nvgHSL(colorHue, saturation, 0.5f);
}

json_t* VerticalTextModule::dataToJson() {
    json_t* rootJ = json_object();
    
    // Guardar texto
    json_object_set_new(rootJ, "text", json_string(text.c_str()));
    
    // Guardar texto original si existe
    if (!originalText.empty()) {
        json_object_set_new(rootJ, "originalText", json_string(originalText.c_str()));
    }
    
    // Guardar estado de los efectos
    json_object_set_new(rootJ, "randomOrderActive", json_boolean(randomOrderText));
    json_object_set_new(rootJ, "symbolsActive", json_boolean(symbolsText));
    json_object_set_new(rootJ, "randomLettersActive", json_boolean(randomLettersText));
    json_object_set_new(rootJ, "rotateTextActive", json_boolean(rotateText));
    
    // Guardar índice de fuente
    json_object_set_new(rootJ, "fontIndex", json_integer(currentFontIndex));
    
    // Guardar tamaño de fuente
    json_object_set_new(rootJ, "fontSize", json_real(fontSize));
    
    // Guardar color
    json_object_set_new(rootJ, "colorHue", json_real(colorHue));
    
    // Guardar saturación
    json_object_set_new(rootJ, "saturation", json_real(saturation));
    
    // Guardar glow
    json_object_set_new(rootJ, "glow", json_real(currentGlow));
    
    // Guardar espaciado
    json_object_set_new(rootJ, "letterSpacing", json_real(letterSpacing));
    
    return rootJ;
}

void VerticalTextModule::dataFromJson(json_t* rootJ) {
    json_t* textJ = json_object_get(rootJ, "text");
    if (textJ) {
        text = json_string_value(textJ);
        if (textField) {
            textField->setText(text);
        }
    }
    
    json_t* fontIndexJ = json_object_get(rootJ, "fontIndex");
    if (fontIndexJ) {
        currentFontIndex = json_integer_value(fontIndexJ);
        if (currentFontIndex >= fontPaths.size()) {
            currentFontIndex = 0;
        }
    }

    json_t* fontSizeJ = json_object_get(rootJ, "fontSize");
    if (fontSizeJ) {
        fontSize = json_real_value(fontSizeJ);
    }

    json_t* colorHueJ = json_object_get(rootJ, "colorHue");
    if (colorHueJ) {
        colorHue = json_real_value(colorHueJ);
    }

    json_t* saturationJ = json_object_get(rootJ, "saturation");
    if (saturationJ) {
        params[SATURATION_PARAM].setValue(json_real_value(saturationJ));
    }
    
    json_t* saturatedJ = json_object_get(rootJ, "saturated");
    if (saturatedJ) {
        saturated = json_boolean_value(saturatedJ);
    }

    json_t* glowJ = json_object_get(rootJ, "glow");
    if (glowJ) {
        currentGlow = json_real_value(glowJ);
    }

    json_t* spacingJ = json_object_get(rootJ, "letterSpacing");
    if (spacingJ) {
        letterSpacing = json_real_value(spacingJ);
    }

    // Cargar estado de los efectos de texto
    json_t* originalTextJ = json_object_get(rootJ, "originalText");
    json_t* randomOrderActiveJ = json_object_get(rootJ, "randomOrderActive");
    json_t* symbolsActiveJ = json_object_get(rootJ, "symbolsActive");
    json_t* randomLettersActiveJ = json_object_get(rootJ, "randomLettersActive");
    json_t* rotateTextActiveJ = json_object_get(rootJ, "rotateTextActive");
    
    if (originalTextJ) {
        originalText = json_string_value(originalTextJ);
        
        if (randomOrderActiveJ) {
            randomOrderText = json_boolean_value(randomOrderActiveJ);
        }
        
        if (symbolsActiveJ) {
            symbolsText = json_boolean_value(symbolsActiveJ);
        }
        
        if (randomLettersActiveJ) {
            randomLettersText = json_boolean_value(randomLettersActiveJ);
        }
        
        if (rotateTextActiveJ) {
            rotateText = json_boolean_value(rotateTextActiveJ);
        }
    }
}

// Context menu implementation moved to VerticalTextPanel

// --- VerticalTextPanel Implementation ---

VerticalTextPanel::VerticalTextPanel(VerticalTextModule* module) {
    setModule(module);
    box.size = Vec(RACK_GRID_WIDTH * 8, RACK_GRID_HEIGHT);

    // Panel background
    {
        SvgPanel* panel = new SvgPanel();
        panel->box.size = box.size;
        panel->setBackground(APP->window->loadSvg(asset::plugin(pluginInstance, "res/VerticalPanel.svg")));
        addChild(panel);
    }

    // Define control area dimensions
    float panelHeight = box.size.y;
    float controlMarginLeft = RACK_GRID_WIDTH * 1.5f;
    
    // Adjust the control area to use more of the panel height
    float marginTop = 25.0f;  // Space from top
    float marginBottom = 25.0f;  // Space from bottom
    float controlsAreaHeight = panelHeight - marginTop - marginBottom;
    
    // Calculate spacing for 10 controls
    const int numControls = 10;
    float spacing = controlsAreaHeight / (numControls - 1);
    float startY = marginTop;

    // Array to store Y positions
    float yPositions[numControls];
    for (int i = 0; i < numControls; i++) {
        yPositions[i] = startY + (spacing * i);
    }

    // Add controls in order, using the pre-calculated positions
    
    // 1. Font Selection
    addParam(createParamCentered<RoundBlackKnob>(
        Vec(controlMarginLeft, yPositions[0]),
        module,
        VerticalTextModule::FONT_PARAM
    ));

    // 2. Font Size Knob
    addParam(createParamCentered<RoundBlackKnob>(
        Vec(controlMarginLeft, yPositions[1]),
        module,
        VerticalTextModule::FONT_SIZE_PARAM
    ));

    // 3. Font Size CV
    addInput(createInputCentered<PJ301MPort>(
        Vec(controlMarginLeft, yPositions[2]),
        module,
        VerticalTextModule::FONT_SIZE_INPUT
    ));

    // 4. Color Hue
    addParam(createParamCentered<RoundBlackKnob>(
        Vec(controlMarginLeft, yPositions[3]),
        module,
        VerticalTextModule::COLOR_PARAM
    ));

    // 5. Color CV
    addInput(createInputCentered<PJ301MPort>(
        Vec(controlMarginLeft, yPositions[4]),
        module,
        VerticalTextModule::COLOR_INPUT
    ));

    // 6. Saturation
    addParam(createParamCentered<RoundBlackKnob>(
        Vec(controlMarginLeft, yPositions[5]),
        module,
        VerticalTextModule::SATURATION_PARAM
    ));

    // 7. Clock Input
    addInput(createInputCentered<PJ301MPort>(
        Vec(controlMarginLeft, yPositions[6]),
        module,
        VerticalTextModule::CLOCK_INPUT
    ));

    // 8. Glow Amount
    addParam(createParamCentered<RoundBlackKnob>(
        Vec(controlMarginLeft, yPositions[7]),
        module,
        VerticalTextModule::GLOW_PARAM
    ));

    // 9. Glow CV
    addInput(createInputCentered<PJ301MPort>(
        Vec(controlMarginLeft, yPositions[8]),
        module,
        VerticalTextModule::GLOW_INPUT
    ));

    // 10. Letter Spacing
    addParam(createParamCentered<RoundBlackKnob>(
        Vec(controlMarginLeft, yPositions[9]),
        module,
        VerticalTextModule::SPACING_PARAM
    ));

    // TextField setup (keep it out of view but accessible)
    if (module && module->textField) {
        module->textField->box.pos = Vec(-1000, -1000);
        module->textField->visible = true;
        addChild(module->textField);
    }


}

void VerticalTextPanel::appendContextMenu(Menu* menu) {
    // Cast module to the correct type
    VerticalTextModule* vTextModule = dynamic_cast<VerticalTextModule*>(module);
    if (!vTextModule) return; // Should not happen if module is set correctly

    // Ensure the textField exists before adding the menu item
    if (vTextModule->textField) {
        menu->addChild(new MenuLabel()); // Separator
        // Pass the module instance and its textField to the custom menu item
        menu->addChild(new TextMenuItem(vTextModule, vTextModule->textField));
    }
    
    // Eliminada la opción para crear expander que causaba problemas
}

void VerticalTextPanel::drawLayer(const DrawArgs& args, int layer) {
    ModuleWidget::drawLayer(args, layer);

    if (layer != 1) return;

    VerticalTextModule* module = dynamic_cast<VerticalTextModule*>(this->module);
    if (!module || module->text.empty()) return;

    std::shared_ptr<Font> font = APP->window->loadFont(module->getCurrentFontPath());
    if (!font) return;

    nvgSave(args.vg);

    // Optimización del área de texto
    float controlAreaWidth = RACK_GRID_WIDTH * 2.5f;
    float textAreaX = controlAreaWidth;
    float textAreaWidth = box.size.x - controlAreaWidth;
    float textCenterX = textAreaX + (textAreaWidth * 0.55f); // Ajustado para mejor centrado

    // Configuración de fuente
    nvgFontSize(args.vg, module->fontSize);
    nvgFontFaceId(args.vg, font->handle);
    
    // Obtener el texto a dibujar
    std::string textToDraw = module->text;
    
    // Calcular altura aproximada de cada carácter
    float charHeight = module->fontSize * module->letterSpacing;

    // Aplicar efecto espejo horizontal si está activo
    bool mirrorH = module->mirrorHText;
    
    // Aplicar efecto espejo vertical si está activo
    bool flipVertical = module->mirrorVText;
    
    // Cálculo de posición inicial con espaciado reducido
    float totalTextHeight = textToDraw.length() * charHeight;
    float startY = (box.size.y - totalTextHeight) * 0.4f;

    // Si el espejo vertical está activo, invertimos la dirección de renderizado
    float currentY = startY;
    if (flipVertical) {
        // Para espejo vertical, comenzamos desde abajo
        currentY = box.size.y - startY - charHeight;
    }

    // Configuración de color y brillo
    float globalBrightness = settings::rackBrightness;
    float inverseBrightness = 1.0f - globalBrightness;
    NVGcolor textColor = module->getCurrentColor();
    
    // Optimización del color del glow
    int glowAlpha = static_cast<int>(0xFF * (0.75f + inverseBrightness * 0.25f));
    NVGcolor glowColor = nvgRGBA(
        static_cast<int>(textColor.r * 255), 
        static_cast<int>(textColor.g * 255), 
        static_cast<int>(textColor.b * 255), 
        glowAlpha
    );

    // Configuración de alineación
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
    
    // Declarar la variable str para almacenar cada carácter
    char str[2] = {0, 0};
    
    // Dibujado de caracteres con mejor rendimiento
    for (char c : textToDraw) {
        str[0] = c;
        
        float glowIntensity = module->currentGlow;
        
        // Aplicar transformación para espejo horizontal
        nvgSave(args.vg);
        if (mirrorH) {
            // Aplicar espejo horizontal alrededor del centro del área de texto
            nvgTranslate(args.vg, textCenterX, 0);
            nvgScale(args.vg, -1, 1);
            nvgTranslate(args.vg, -textCenterX, 0);
        }
        
        // Stronger outer glow
        nvgFontBlur(args.vg, glowIntensity + (inverseBrightness * 4.0f));
        nvgFillColor(args.vg, nvgRGBA(
            static_cast<int>(textColor.r * 255), 
            static_cast<int>(textColor.g * 255), 
            static_cast<int>(textColor.b * 255), 
            static_cast<int>(0xFF * 0.4f)
        ));
        nvgText(args.vg, textCenterX, currentY, str, nullptr);
        
        // Medium glow layer
        nvgFontBlur(args.vg, (glowIntensity * 0.5f) + (inverseBrightness * 2.0f));
        nvgFillColor(args.vg, nvgRGBA(
            static_cast<int>(textColor.r * 255), 
            static_cast<int>(textColor.g * 255), 
            static_cast<int>(textColor.b * 255), 
            static_cast<int>(0xFF * 0.6f)
        ));
        nvgText(args.vg, textCenterX, currentY, str, nullptr);
        
        // Inner glow
        nvgFontBlur(args.vg, (glowIntensity * 0.25f) + inverseBrightness);
        nvgFillColor(args.vg, nvgRGBA(
            static_cast<int>(textColor.r * 255), 
            static_cast<int>(textColor.g * 255), 
            static_cast<int>(textColor.b * 255), 
            static_cast<int>(0xFF * 0.8f)
        ));
        nvgText(args.vg, textCenterX, currentY, str, nullptr);
        
        // Sharp text on top
        nvgFontBlur(args.vg, 0);
        nvgFillColor(args.vg, textColor);
        nvgText(args.vg, textCenterX, currentY, str, nullptr);
        
        // Restaurar transformación
        nvgRestore(args.vg);
        
        // Actualizar la posición Y según la dirección
        if (flipVertical) {
            currentY -= charHeight; // Movemos hacia arriba para espejo vertical
        } else {
            currentY += charHeight; // Movemos hacia abajo normalmente
        }
    }

    nvgRestore(args.vg);
}

// --- Model Definition ---
// Forward declaration needed in plugin.hpp
Model* modelVerticalTextModule = createModel<VerticalTextModule, VerticalTextPanel>("VerticalText");
