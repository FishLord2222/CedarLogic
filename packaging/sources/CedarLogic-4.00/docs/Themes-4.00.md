# Themes in CedarLogic 4.00

Open **Edit → Preferences → Appearance**. Choose Follow system, Light or Dark for the application. Enable **Advanced: custom themes** to show presets, the color editor, import and export. This toggle defaults to off; hiding it keeps the active theme. The setting is saved with Apply or OK, and Cancel discards changes. Each theme contains independent light and dark palettes; use the Light/Dark edit buttons to choose which palette to edit.

## Color sections

- **Interface:** window, panel/menu, raised controls, border, main/secondary text, accent and text on accent.
- **Canvas:** background, gate outlines, labels, grid, selection outline/fill, wire preview, pin hover and connection targets.
- **Signals:** low, high, floating/disconnected, unknown and conflicting wires/indicators, plus display segments.
- **Oscilloscope:** background, grid, labels and each signal-state trace.

Click a color swatch for presets, a saturation/brightness square, hue slider, HEX input and numeric RGB controls. Grid and selection fills also support opacity. HEX uses #RRGGBB, or #AARRGGBB for colors with opacity. The text contrast indicator is advisory; it does not prevent personal color choices.

Choose **Rounded** or **Square** for application controls, panels, menus and dialogs. With Advanced off, changing the built-in control shape is a basic preference and does not create a named theme. Circles that convey circuit geometry remain circular. Native desktop window decorations and OS file pickers remain controlled by the operating system.

## Saving and sharing

Edits remain pending until Apply or OK. **Apply** saves the theme and pending library edits; **OK** saves and closes. **Cancel** keeps the last applied appearance and discards pending library edits. Changing a built-in color creates a custom draft; the built-in remains available in the preset list.

Enter a theme name and use **Save copy** to keep another preset. Applying an existing custom theme updates it. Delete removes a custom theme from the pending library; Cancel can undo that deletion until Apply. The built-in cannot be deleted.

**Export** writes the current draft to a `.cedartheme.json` file, which can be shared with other CedarLogic users. **Import** validates a theme and adds it to the pending library; importing a duplicate name creates a numbered copy. Import never overwrites an existing preset. Apply commits imported themes. An explicitly exported file remains on disk if you later cancel Preferences.

The `res/themes` folder contains **Midnight Violet** and **Blueprint** example files. Import either to try both palettes and the shape setting.

## File format

Theme files are UTF-8 JSON with `format: "cedarlogic-theme"`, numeric `version: 1`, a 1–80 character `name`, `shape: "rounded"` or `"square"`, and `palettes.light` / `palettes.dark`. Each palette contains all 32 supported color roles, using the keys in the example files. Local preset IDs are not exported.

The importer rejects malformed JSON, unsupported versions, missing/unknown roles, invalid colors, opacity in unsupported roles, and files larger than 256 KiB. Files contain color data only; they cannot load scripts, fonts, images or external resources. Exports use atomic replacement to avoid incomplete files.

## Circuits and exports

Themes affect appearance and never change circuit files, topology, simulation values or signal meaning. Custom colors are used in colored image exports. Black-and-white circuit exports and printing preserve the original black-on-white output. Theme settings are stored in user preferences, separately from circuit documents.
