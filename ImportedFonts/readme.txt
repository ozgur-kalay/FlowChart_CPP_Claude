FlowChart - ImportedFonts folder
================================

FlowChart lists the fonts installed in Windows first. Fonts you put in this folder are added at the
bottom of the font list, under "Imported fonts". The folder is read once when the app starts.

- Supported files: .ttf and .otf (font collections, .ttc, are not supported yet).
- File names don't matter: each font file says which family it belongs to and whether it is bold
  and/or italic, so MyFont-Regular.ttf, MyFont-Bold.ttf etc. are grouped as one family.
- If a family has no bold or italic file, bold / italic are imitated.
- Only English (printable ASCII) text is supported for now.
