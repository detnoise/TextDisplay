# TextDisplay Plugin for VCV Rack

A powerful text display and effects plugin for VCV Rack that allows you to display customizable vertical text with advanced visual effects and real-time modulation capabilities.

## Features

### VerticalText Module
- **Vertical Text Display**: Display user-editable text in a vertical layout
- **Dynamic Font System**: Choose from multiple fonts loaded from the `res/fonts` directory
- **Real-time Font Size Control**: 8-76pt range with CV modulation support
- **HSL Color System**: Full hue control with CV input and saturation modulation
- **Clock-based Saturation Toggle**: Switch between saturated and desaturated states
- **Glow Effects**: Adjustable glow intensity with CV control
- **Letter Spacing**: Customizable character spacing (0.4x - 1.2x)
- **Context Menu Text Editing**: Right-click to edit text directly

### TextExpander Module
Add advanced text effects to your VerticalText module:
- **Mirror Effects**: Horizontal and vertical text mirroring
- **Text Rotation**: 180° text rotation
- **Random Order**: Randomize character sequence
- **Symbol Replacement**: Replace text with random symbols
- **Random Letters**: Random letter substitution
- **Single Character Effects**: Trigger-based individual character randomization
- **Text Reset**: Restore original text

## Usage

### Basic Text Display
1. Add the **VerticalText** module to your patch
2. Right-click on the module and select "Edit Text"
3. Enter your desired text
4. Use the controls to customize appearance:
   - **Font**: Select from available fonts
   - **Size**: Adjust font size (8-76pt)
   - **Color**: Control hue (0-360°)
   - **Saturation**: Base saturation level
   - **Glow**: Glow effect intensity
   - **Spacing**: Letter spacing multiplier

### CV Modulation
- **Font Size CV**: Modulate text size in real-time
- **Color CV**: Control hue with CV signals
- **Clock Input**: Toggle saturation on/off
- **Glow CV**: Modulate glow intensity

### Adding Effects with TextExpander
1. Place a **TextExpander** module adjacent to your **VerticalText** module
2. Connect gate/trigger signals to the expander inputs:
   - **Mirror H/V**: Toggle horizontal/vertical mirroring
   - **Random Order**: Randomize character sequence
   - **Symbols**: Replace text with symbols
   - **Random Symbol**: Trigger single character replacement
   - **Random Letters**: Toggle random letter substitution
   - **Rotate 180°**: Flip text upside down
   - **Reset**: Restore original text

### Multiple Expanders
You can chain multiple **TextExpander** modules on both sides of a **VerticalText** module for complex effect combinations.

## Technical Specifications

- **Panel Size**: 8HP (VerticalText), 1HP (TextExpander)
- **CV Input Range**: 0-10V
- **Font Size Range**: 8-76 points
- **Color Range**: Full HSL spectrum
- **Expander Protocol**: Bidirectional communication
- **State Persistence**: All settings saved with patch

## Font Support

The plugin automatically loads fonts from the `res/fonts` directory. Supported formats include standard system fonts. The font selection knob cycles through all available fonts.

## Support

For bug reports and feature requests, please use the [Issues](../../issues) page.

## Changelog

### Version 2.0.0
- Added TextExpander module with advanced effects
- Implemented expander communication protocol
- Added text rotation and mirroring effects
- Enhanced CV modulation capabilities
- Improved font loading system
- Added letter spacing control

### Version 1.0.0
- Initial release
- Basic vertical text display
- Font selection and sizing
- Color and glow controls
- CV modulation support