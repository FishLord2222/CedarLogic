# CedarLogic 4.00 🎉

## 🐧 Linux compatibility update

The RPM and AppImage now support systems with glibc 2.41 or newer, including the reported Nobara setup. The compatibility build was also tested on Fedora. The RPM revision is **4.00-3**.

## 🔧 Comparator hotfix

Comparators saved in an earlier 4.00 preview can now be converted to individual pins from their options. Disconnect any A/B data bus first; comparison and cascade side wires can stay connected. The conversion supports undo and redo. New comparators continue to use individual pins.

The comparator hotfix shipped with RPM **4.00-2** and Windows **4.0.0.21**. The Linux compatibility update above supersedes that RPM and AppImage.
The attached source archive contains the hotfix; the v4.00 tag records the original release.

This is the biggest update I’ve made to CedarLogic, and it will be my last major update for a while. I hope you enjoy it!

## 🎨 Custom themes

- Customize light and dark palettes across the interface, canvas, signals, and oscilloscope.
- Try the included Gruvbox theme, with light and dark variants.
- Choose rounded or square controls, and import or export your own themes.
- Enable **Advanced: custom themes** to edit and share custom themes.
- Switch between light and dark mode from the toolbar.

## 🔌 New components

- **Direct-drive 7- and 16-segment displays:** Control individual segments and choose between individual pins and a bus connection. Both support active-high and active-low signals.
- **Busses:** Find bus ends and related components together in Busses and Fun to clean up wiring. Displays have a direct bus option; RAMs, ROMs, adders, and comparators use individual pins connected through bus ends.
- **Character ROM:** Drive a 16-segment display with a character code. Edit the built-in glyphs, create a custom font, and import or export fonts.
- **Small on/off switch:** The familiar switch in a smaller size for dense circuits.

## ✨ Quality of life

- Edit TO/FROM names and labels directly on the canvas.
- Enter a precise simulation speed beside the toolbar slider.
- Choose whether right-click opens component options or rotates components.
- Search the help index and use the new Character ROM and display tutorial.
- Enjoy subtle animations in the sidebar and menus.
- The obsolete Z80 tutorial has been removed.

## 🛠️ Other changes and fixes

- New CedarLogic logo and icon.
- Chips is now **Busses and Fun**; the 3×8 decoder has moved to the decoder section.
- Rotated keypad numbers retain their orientation, order, and correct values; rotated decoder labels remain readable.
- Improved wire picking, rotated-pin alignment, interrupted-drag handling, and recovery of certain saved collapsed routes.
- Improved fitting of very large circuits and preserved bus stroke widths when theme colors change.

## 📦 Downloads

- **Fedora / Linux:** Install the RPM or run the AppImage. The Linux builds require glibc 2.41 or newer.
- **Windows:** Run the Windows setup executable.
- **Source:** Download the maintained source archive.

## 🙏 Thanks and AI disclosure

Thank you to the CedarLogic contributors and to [Kieran / taciturnaxolotl](https://github.com/taciturnaxolotl) for the upstream work on which this release builds. Thank you as well to everyone who tested CedarLogic and shared feedback!

AI tools were used in creating this release. I take full responsibility for my use of AI and for the resulting release.
