Gateway's VGA colours (2026-11-30), worked out from the files and DOSBox shots - scratch only for the shots.
  daxdump.cpp  every block of a DAX file raw: g++ -I src -o daxdump daxdump.cpp src/engine/dax.cpp; daxdump X.DAX dir
  pic.py       a Gateway picture block's header, parts and pixel values (5 bit planes a row)
  map.py       pic.py's values against a DOSBox PPM shot: each value's colour(s) on screen
Shots: tools/devkit/dosbox/dosrun.sh <copy> "GAME UseStart" <script> <dir>, GAME.CFG's first line V (VGA) or E (EGA).
Result: values 0-15 the standard EGA colours in both modes; in VGA values 16-31 from the picture's 24-byte part -
byte 3i+k: low nibble channel k (R, G, B) of colour 16+i, high nibble of colour 24+i; DAC = nibble x 4.
Checked: TITLE 1, 3, 4, 5 - every pixel (TITLE 4 uses all 32 values).
