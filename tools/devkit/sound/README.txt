Sound effects against DOSBox (2026-11-29, Champions):
  DOSBox: [dosbox] captures=<dir>, nosound=false, pcspeaker=true (tandy=on for Tandy); the game's own setup
  asked (its CFG removed: Champions [5] PC); Ctrl+F6 (xdotool key ctrl+F6) starts / stops a WAV capture.
  Engine: SOUNDMODE=2 (PC speaker; 1 Tandy) SOUNDTEST=n-n SOUNDWAV=eN.wav (playsim) - one effect a file.
  match.py <capture.wav> e*.wav: every sound in the capture (10 ms pitch track) matched to the closest effect
  (mean |log| of the pitch ratio; under ~0.25 a match). track.py <wav> [t0 t1]: one pitch track to read by eye.
  Captures and renders are game sound: scratch only.
