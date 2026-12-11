PAFFETTI DUB CHORDS  v0.4
Powered by Black Loops

Dub techno chord stab sampler: every key plays a full chord.
373 stabs in 10 categories (Mango, Basik Channel, Woompf, Phylops, Mauritzio,
Riddim & Sound, Chain Reaktion, Swayzek, Moving, Dubmuja) plus your own folder.
100 presets. Interface in English, Italiano, Deutsch, Espanol, Francais, Japanese.
(Leggi LEGGIMI.txt per l'italiano.)

MANUAL INSTALL (macOS) - or just use the Installer
1. Copy "Paffetti Dub Chords.vst3" to:
   Macintosh HD > Users > (you) > Library > Audio > Plug-Ins > VST3
2. Copy "Paffetti Dub Chords.component" to:
   Macintosh HD > Users > (you) > Library > Audio > Plug-Ins > Components
   (the Library folder is hidden: in Finder use Go > Go to Folder
   and type  ~/Library/Audio/Plug-Ins )
3. The plugin is not signed by Apple: the first time, open Terminal and paste
   these two commands, one at a time:

   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Paffetti Dub Chords.vst3"

   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Paffetti Dub Chords.component"

4. In Ableton Live: Settings > Plug-Ins > "Rescan".
   You will find it in the instruments under Black Loops.

HOW TO PLAY
- C3 plays the chord at its original pitch; the other keys transpose it.
- PRESETS: the display at the top. < > = previous/next preset, click the name =
  menu by category (10 presets for each of the 10 categories, levels matched).
  You can always change the stab by hand: the preset name gets an asterisk (*).
- SAVE: stores your own preset (sound, knobs and FX order). Your presets are in the
  menu under MY PRESETS and come back in every project and every new instance.
- "?" button: loads a random preset. RANDOM: picks a random stab from the whole library.
- COMPUTER KEYBOARD (click the plugin window first):
  down/up arrow = next/previous stab, right/left arrow = category,
  Page Down/Up = next/previous preset.
- The small screen under the list shows the waveform and where each voice is playing.
- Double-click a knob = default value.
- DUB FILTER: every hit has its own filter (LP/BP/HP) with envelope, RANDOM and a
  tempo-synced LFO. This is where the movement comes from: try BP, CUTOFF around 700,
  LFO 4 bar, DEPTH 40%.
- SYNC on: LFO, delay, phaser and flanger follow the project tempo.
- SWEEP in TAPE DELAY: a filter that opens and closes inside the repeats (2/8/32 bars).
- SPRING: three models. TANK = three short springs with the classic "drip";
  LONG = longer springs, bigger wash; MK1 = the first version of the plugin
  (projects saved before v0.4 reopen with MK1, so they sound exactly the same).
- ROUTING: opens the FX ORDER panel. Drag the blocks or use the arrows to choose
  the order of DUB FILTER, PHASER, FLANGER, TAPE DELAY, SPRING and TAPE SAT.
  With the filter in first position it works on every hit; further down the chain
  it works on the whole mix, echoes included. The order is saved in presets and projects.
- + MY SAMPLES: choose a folder with your WAV/AIFF/FLAC files. The folder is remembered
  for every project. If the file name contains the chord (e.g. "Cm7", "F#min") the
  plugin detects the root, otherwise C3 = original pitch.
- LANGUAGE (bottom right): EN IT DE ES FR JP. The choice is remembered.

Fonts: Press Start 2P, VT323 and DotGothic16 (SIL Open Font License 1.1).
