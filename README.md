<h1 align="center">BLANDA</h1>
<p align="center"><strong>A free three-layer synthesizer for Windows x64 · VST® 3 · by Wiseman</strong></p>

<p align="center">
  <a href="https://github.com/Visemannen/BLANDA/releases/download/v2.0/Install-BLANDA.exe"><img src=".github/media/install.svg" width="218" alt="Download the Windows installer (.exe)"></a>
  <a href="https://github.com/Visemannen/BLANDA/releases/download/v2.0/BLANDA.vst3"><img src=".github/media/plugin.svg" width="218" alt="Download the single .vst3 file"></a>
  <a href="https://visemannen.github.io/BLANDA/#listen"><img src=".github/media/listen.svg" width="218" alt="Hear 100 BLANDA sounds"></a>
</p>

<p align="center"><a href="https://visemannen.github.io/BLANDA/">Visit the BLANDA website</a> · <a href="https://visemannen.github.io/BLANDA/guide.html#instrument">Player’s guide</a> · <a href="https://github.com/Visemannen/BLANDA/releases/tag/v2.0">All downloads</a> · <a href="https://discord.com/invite/PeJfSu767P">Join Discord</a></p>

Like the weight of a bass sound but want a different attack? Lock the low layer, let the same riff loop and press **∞ BLANDA**. The bottom stays in place while you try a metallic strike, a softer edge or a breath of noise over it.

[![BLANDA in Studio Console view with its three layer strips, pitch and modulation wheels, spectrum, macros and effects](docs/blanda.png)](https://visemannen.github.io/BLANDA/#listen)

## Play your first sound

1. **Pick a family.** Load BLANDA on an instrument track. Choose **Bass** for a single-note line, **Keys** for chords or **Pad** for a slow swell. Press **∞ BLANDA**, then play a few notes.
2. **Listen to the layers.** Lower the three faders and bring them up one at a time. Each layer has its own pan, attack, release and filters. Use the circular arrow on one active, unlocked layer to give just that part a new sound.
3. **Give it movement.** Hold a chord and ease up **Wobble**. Turn **Bright** down to soften the top end, then add a little chorus or a tempo-synced delay. Lock a knob to keep its setting on the next roll.

BLANDA generates its sounds as you go. Eleven families draw on subtractive, wavetable, FM, phase modulation and texture engines. A **seed** is a number that recalls a starting sound. [Listen to 100 examples](https://visemannen.github.io/BLANDA/#listen), copy a seed and paste it into **Base Seed**. Save a preset to keep your edits and effects too. Your library starts empty.

## Take the parts you like

Press **B+** to try a change while keeping A. For a fresh idea, open **Takes → ∞ New random take**. Each new take gets its own letter, name and undo history. Use **Pin reference** to keep a favourite one click away as you compare up to 26 variations.

<p align="center"><img src=".github/media/takes.png" width="670" alt="Build from Takes with A for the low end, B for a bell attack, C for air and D for the effects"></p>

In this example, **Build from Takes** combines the low end of A, the bell attack of B and a little air from C, then runs the result through D’s effects. Click **Create E** to play the new combination. A through D stay available. E uses the active take’s macros, gain and voicing.

Choose **Save as… → All takes** to keep the whole set in one preset. Use **Current take** to share just the sound you finished. Older single sounds and A/B projects still load. To reopen a new format 2 preset, use a version of BLANDA with Takes support.

## Install BLANDA

Close your DAW and **choose one** of these downloads. Both contain the same instrument.

| Windows x64 | How to use it |
| --- | --- |
| [**Download Install-BLANDA.exe**](https://github.com/Visemannen/BLANDA/releases/download/v2.0/Install-BLANDA.exe) | **Recommended.** Run the wizard, approve the administrator prompt and follow the steps. On an upgrade, choose whether to keep the previous plug-in. |
| [**Download BLANDA.vst3**](https://github.com/Visemannen/BLANDA/releases/download/v2.0/BLANDA.vst3) | For manual installation, place the single file in `C:\Program Files\Common Files\VST3`. Keep just one copy in your scan folders. |

Reopen your DAW, rescan instruments and add **BLANDA** to a MIDI track. Click **? → Guide** for examples or click the **BLANDA** logo for About.

Both files are unsigned. Windows may show a warning. Check the [SHA-256 checksums](https://github.com/Visemannen/BLANDA/releases/download/v2.0/BLANDA-2.0-Direct-SHA256.txt), [requirements](#system-requirements) and [Windows privacy notice](#windows-privacy-notice) before installing.

## System requirements

Use Windows x64 with the Microsoft Edge WebView2 Evergreen Runtime and the [Microsoft Visual C++ x64 Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist/). The standalone application works without a DAW. BLANDA uses a local interface and has no BLANDA account, online activation or subscription. Windows and its runtime components can check for updates separately. Windows 11 normally includes the Evergreen Runtime. If the editor cannot start, update or repair the stable Runtime in its default location and restart your host. Microsoft supplies the Runtime separately under its own terms.

Back up projects before upgrading. Keep only one copy with the same class ID in plug-in scan folders. Keep preset folders in place.

<details>
<summary><strong>Installation, automatic backup, restore and removal</strong></summary>

### Using the wizard

Choose one [Windows x64 download](https://github.com/Visemannen/BLANDA/releases/tag/v2.0). Both contain the same plug-in. Close your DAW first. Check custom scan folders for duplicate copies.

- **Install-BLANDA.exe** opens the Windows setup wizard. Approve the administrator prompt to install for all users. Select **Next**, read the requirements and notices, then review **Ready to Install**. Select **Install** and then **Finish**. The instrument goes in the system VST3 folder. On a first installation there is no backup question.
- **BLANDA.vst3** is the same plug-in for manual installation. Copy it to `C:\Program Files\Common Files\VST3`. Back up any existing copy outside your scan folders before replacing it.

The wizard uses Microsoft .NET Framework 4 and checks for Visual C++ and WebView2 before installation. No development tools are needed. If you cancel the Windows permission prompt, setup exits before installing BLANDA.

For a manual installation on just your account, use `%LOCALAPPDATA%\Programs\Common\VST3\BLANDA.vst3` only if your host scans that folder. For Reason, use the system folder above. Keep one copy.

Both files are unsigned. Compare the SHA-256 digest with the published checksums before use. Windows may show a warning or block an unknown application. Only use files from a trusted source.

Restart your host and rescan instruments. If your host requires a VST3 bundle, use the full bundle from a source build in place of the single file.

## Update, restore or uninstall

Close your audio host and run **Install-BLANDA.exe** again. If setup recognises an existing version, including a matching manual installation, the **Automatic backup** page asks whether to keep it. Choose each time. Neither option is preselected.

- **Yes** saves the previous plug-in in a new folder under `C:\Program Files\Common Files\BLANDA Backups`. Setup verifies the copy and shows the path when it finishes. If setup cannot save it, the replacement stops.
- **No** replaces the recognised plug-in without keeping a backup. Setup creates no BLANDA Backups folder and leaves any older backups alone. Temporary recovery files are cleared after a successful installation. Choose **Yes** if you might need the old version.
- **Review your choice** on the next page. Use **Back** to change it or **Cancel** to leave before installation. The same choice applies to a recognised 1.1 or preview bundle, including its metadata. Projects and presets are separate. Save them yourself before upgrading.
- **If setup stops**, close the host and retry. Setup checks the shared VST3 folder and tries to check the desktop and setup accounts. It stops for a conflicting BLANDA copy or an unsafe destination. It skips unrelated folder links and may miss copies in inaccessible folders. Check extra scan folders and other accounts separately. Leave other plug-ins in place. If setup reports recovery files after an interruption, check the path shown and keep the previous version safe before retrying.
- **Uninstall** from **Windows Settings → Apps → Installed apps → BLANDA 2.0 (VST3)** and confirm. Setup checks the installed plug-in before removal. Projects, presets and saved backups stay in place. If you only copied the VST3 manually, close the host and remove that file yourself.
- **Restore** a saved version with your host closed. Uninstall the current version first, then copy one saved .vst3 file or complete .vst3 folder back into the system VST3 folder. Rescan instruments before opening a copy of your project.

</details>

<details>
<summary><strong>Full instrument guide · 15 chapters</strong></summary>

## Instrument guide

Open **? → Guide** in BLANDA to search these chapters and jump to a control.

### Quick start

**Make a sound** — Load BLANDA on an instrument track. Send a MIDI note from your keyboard or piano roll. Pick a Family, open all three layer padlocks and press ∞ BLANDA. Play the same phrase again to hear what changed.

**Your first preset** — BLANDA starts with an empty library. There are no factory presets. Open the preset name and choose Save your first sound, or use Save. Give it a name and a few tags.

**Keep a favourite** — Press B+ to copy A and switch to B. Turn a knob or roll a layer. Compare with A. Open Takes to create more variations. Save all takes in one preset.

**Help while playing** — Open ? and point to a control or focus it with Tab. Choose Expert for values and technical detail, Basics for a short explanation. The controls stay live. Clicking still changes the sound. Split keeps the graph visible. Esc closes help.

**Try this** — Start with Pad. Hold three notes, lower Reverb and bring up Bright. Save the sound before trying a new roll.

### How BLANDA works

**Recipe and layers** — A base seed chooses a sound family, a combination of engines for L1, L2 and L3, and starting values for the sound. Each layer has its own engine, level, pan, envelope and filters. The layers share macros and effects.

**What changes now?** — A layer’s ON switch acts immediately. The Family menu, Next ∞ switches and Link buttons prepare a future full roll. The lit labels at the bottom show which layers will start and which sections will follow.

**What stays?** — A base seed recalls the starting recipe. A preset can store a single sound or a set of named takes. Your host project keeps the whole working set, including unsaved edits. Record notes and MIDI movements in the host.

**Read the panel** — Each layer shows its engine code. A dot on its arrow marks a local variation. Gold padlocks protect values during rolls. Edited means you have unsaved changes.

**Try this** — Compare a full roll with a single circular arrow. Watch which engine labels change and whether the base seed changes.

### Sound families

**All Types** — The next full roll can draw from all eleven families. A family sets the character and maximum number of simultaneous voices. The exact engine mix varies by seed.

**Bass · 1 voice** — Low, focused sounds for single-note lines. The low end bypasses the spatial effects after Drive.

**Lead Classic · 4 voices** — Direct, synth-like attacks. Try a short melody with a little pitch bend.

**Lead FM · 4 voices** — Bright, often metallic overtones. Short notes bring out the initial strike.

**Lead Wave · 4 voices** — Changing harmonic shapes. Hold a note and adjust Wobble.

**Stab · 4 voices** — Fast attacks and short endings for rhythmic chords.

**Pluck · 6 voices** — A quick onset with room for overlapping notes in a broken chord.

**Pad · 8 voices** — Slow swells and long releases. Leave gaps to hear the tail.

**Keys · 8 voices** — A clear onset and moderate release for chord playing.

**Strings · 8 voices** — A gentler onset with a sustained, layered sound.

**Texture · 4 voices** — Air, resonances and pulses that can sit behind a pitched layer.

**Wild · 4 voices** — Less predictable combinations of pitched and textured sounds.

**Try this** — Play a low chord on Bass, then open the layer locks, choose Keys and press ∞. Listen for the change in polyphony.

### Sound engines

**SUB · Subtractive** — Starts with harmonically rich oscillators. Filtering shapes the brightness and movement. SUB can play leads and chords as well as bass.

**WT · Wavetable** — Moves between wave shapes. Sustain a note to hear the harmonic balance evolve.

**FM · Frequency modulation** — One oscillator changes another’s frequency. The result can range from a clean tone to bright, bell-like harmonics.

**PM · Phase modulation** — A velocity-sensitive burst of harmonics gives the note its attack. Some variations keep a stronger sustained body. PM follows pitch bend but has no direct CC1 vibrato.

**Texture · Five colours** — AIR adds breath. BOW has a sustained, bowed edge. GLS gives a glassy resonance. PLS pulses rhythmically. REED adds a reedy buzz. These codes describe five styles of the same engine.

**Reading the codes** — The layer arrow chooses a different engine for one active, unlocked layer. The Texture macro colours the sound across engines. It does not choose a Texture style.

**Try this** — Switch off the other two layers and roll the remaining one. Compare the attack and the sustained tone as the engine code changes.

### Layers

**ON and ∞ ON** — ON plays or mutes a layer now. At least one layer must stay enabled. L1 always starts on a full roll. Use ∞ ON for L2 or L3 to include it on the next full roll. An enabled layer with VOL at zero stays silent.

**VOL and PAN** — Volume balances the layer before shared effects. Pan places it in stereo. Double-click PAN to return to the centre.

**ATK and REL** — Attack sets how gradually a note starts. Release sets the fade after key-up or sustain pedal release. Reverb and delay can continue after that fade.

**HP and LP** — The high-pass filter removes lows as HP rises. The low-pass filter removes highs as LP falls. When the two cutoffs cross, there may be little left to hear. Expert shows target frequencies in Hz.

**Circular arrow and dot** — Roll one active, unlocked layer to change its engine, tone, attack, release and filters. Its volume and pan stay fixed. A dot records the variation. Save a preset to keep it.

**Padlock** — A closed lock protects the layer during rolls, even if it is muted. You can still edit, automate or load a sound. A seed or preset can replace locked layers.

**Try this** — Turn on all three layers. Lock L1 and press ∞ to change L2 and L3 together. Undo reverses that roll in one step.

### Macros

**Gain** — Sets the output level after the effects and before master protection. The dB value shows relative gain. Gain never rolls and has no padlock.

**Bright** — Adds definition to the attack and changes the tone inside each engine. A single setting can sound different across layers.

**Texture** — Shapes overtones and raises the contribution of L2. It also increases the effect of an active Drive.

**Wobble** — Adds pitch and tone movement, raises the contribution of L3 and affects chorus, phaser and echoes.

**Unison** — Spreads voices in pitch. Higher settings can add voices on some engines. The amount depends on the family. Width works later on the stereo mix.

**Try this** — Switch L2 off, turn Texture up and switch L2 back on. Lower Gain to compare at a similar volume.

### Effects

**Chaos** — Changes how the sound moves without choosing another seed. Above 50%, the extra movement includes pitch changes on L2. Editing Chaos on an older sound can switch to the new model. Undo restores the previous one.

**Width** — Sets stereo spread. At 0% the channels meet in mono. At 100% the base width is preserved. Above 100% the modern model limits excessive side energy and bass widening.

**Drive and SAT** — Drive adds saturation before the spatial effects and colours delay feedback. Click SAT ON to set Drive to zero. Click SAT OFF to restore the previous amount, or 25% if none is stored. Tiny nonzero amounts display as &lt;1%. Lock Drive to protect it during rolls.

**Reverb · Room and Damp** — Reverb sets how much space you hear. Room sets the decay target. Damp softens the highs in the tail. Raise Reverb before adjusting Room or Damp.

**Delay · Time and Feedback** — Delay blends in echoes. Time sets their spacing. Feedback recirculates the echoes. Increase it gradually to hear more repeats.

**Chorus · Rate and Depth** — Chorus blends in slightly shifted voices. Rate controls movement speed. Depth controls pitch sweep. Turn up the mix before judging the other two.

**Phaser** — Blends in sweeping notches. Wobble and Chaos change the sweep. Texture affects feedback. Phaser runs on its own clock.

**Sync** — Locks delay Time and chorus Rate to 14 musical divisions. The suffix d means dotted and t means triplet. Sync also ties some movement in SUB, FM and Texture to the host tempo. BLANDA uses 120 BPM if no tempo is available and limits the tempo to 30–400 BPM.

**Try this** — Turn on Sync. Raise Delay and compare 1/8 with 1/8d over a repeating phrase. Keep Feedback low.

### Signal flow

**1 · MIDI and voices** — Notes and velocity feed the three engines. Pitch Bend and Modulation act during performance. The sustain pedal holds released notes until you lift it.

**2 · Each layer** — Engine and envelope → HP → LP → volume and pan. The layer display taps the signal here, before shared effects. Macros shape several stages at once.

**3 · Shared effects** — Layer sum → Drive → Chorus → Phaser → Delay → Reverb. For Bass, the low band splits off after Drive and rejoins after Reverb.

**4 · Output** — Width and Gain shape the final mix. Master protection controls peaks. Mix shows the processed output. Adding up the layer meters will not predict its level.

**Try this** — Compare Drive with Gain. Drive changes the colour going into the effects. Gain changes how loudly you hear the result.

### Randomisation

**Full roll · ∞ BLANDA** — Open all layer locks. The next roll chooses a new base sound in the selected family and rebuilds all three layers, including silent ones. Next ∞ chooses which layers start. Link lets Macros or Effects follow.

**Partial roll · layer locks** — Close at least one layer padlock. ∞ changes only unlocked layers, including those switched off. Their switches, volume and pan stay put. The base seed, family, macros and FX stay fixed. Unlock every layer to resume Family, Next ∞ and Link. With all three locked, ∞ waits for you to unlock one.

**Section ROLL** — Roll Macros or Effects separately even when Link is off or a layer is locked. The Effects group includes Chaos and Width. Shared changes can affect a locked layer.

**Knob locks** — The 17 small locks protect individual macro and effect settings during full and section rolls. Turning or automating a locked knob still works. A seed or preset can replace its value. Save a preset to keep your locks.

**Try this** — Lock Reverb and press ROLL in Effects. The amount stays fixed, but Room and Damp can still change.

### Seeds & sharing

**Base seed** — One billion numbers from 0 to 999999999 identify starting recipes. Some sound similar. Copy sends digits only. Share the BLANDA version and recipe number too. BLANDA 2.0 uses recipe 13.

**Enter or paste** — Focus Base seed and enter up to nine digits. Press Enter or Load seed. Paste with Ctrl+V or the paste button. Groups such as 123 456 789 and 123,456,789 work. Esc cancels an unfinished entry.

**What resets** — Loading the number restores base layers, macros and recipe effects with Sync off. L1 and L2 start on, L3 off. Gain, family choice, Next ∞, links and locks stay local. Undo reverses the load. Local edits and rolls leave the base number unchanged.

**Keep my FX** — Check this before loading a number to retain all eleven effect controls, effect and Chaos models, Chaos, Width, Sync and SAT memory for this load. Two people may then hear different sounds from one number.

**Export selection** — Use Save, choose Current take or All takes and click Export selection. Both include unsaved edits. Choose a new .blanda filename. Export leaves the library and Edited status unchanged. New files use format 2 and need a version of BLANDA that supports Takes.

**Export preset** — Export preset in the library shares the entire saved file. Unsaved changes stay in your session. Older single sounds and pairs can still be imported.

**Import preset** — Select one or more .blanda or older XML files. Review each name, family, seed, version and tags. Choose the destination and optional favourite. A name already in use gets a suggested suffix. Add copies preserves existing files and your playing sound. Review skipped files.

**What travels** — Presets include the layers, local variations, mixer, macros, FX, models, Gain, Sync, locks, generation settings and SAT memory. Match host tempo, automation and MIDI for a fair comparison. Live notes, effect tails and undo history stay outside the file.

**Try this** — Copy a seed from A. Switch to B, change Drive, check Keep my FX and load the number. Compare the two versions.

### Preset library

**Inspect and load** — Select a preset to inspect it silently. Choose a saved take in the Inspect menu. Double-click the row or press Enter to load one sound into the active position. The two load buttons target the reference and comparison positions. Load all replaces your whole working set after confirmation.

**Search and tags** — Search by name, tag, folder or seed. Combine a family with engine filters. Match all requires every selected engine. Match any needs one. Only enabled layers count, including those at zero volume. All selected tags must match.

**More filters** — Filter by layer count, Texture style, Sync and ranges for Drive, Chorus, Phaser, Delay, Reverb, Chaos and Width. A missing value in an old preset cannot match a restricted range.

**Browse and revisit** — Use the star for Favourites. The arrows and shuffle follow the current results. Clear removes the filters without changing the sound. Save search stores the criteria locally. Recently used and Animations are local too.

**Find similar** — Ranks other sounds by family, enabled engines, layer count and effect values. Listen to the matches to decide which ones work.

**Save and Update** — Save creates a new file. Update targets the loaded preset, even when another row is selected. If you load saved C into working F, Update writes F to saved C and preserves the other saved sounds. Replace entire preset replaces all saved takes with the working set. Save as new if the file changed on disk.

**Folders and tags** — Use New folder to organise sounds. Drag a row onto a folder or choose Rename / move to edit its location and comma-separated tags. Deleting a folder moves its presets to Unfiled if possible. Sound Undo cannot reverse file operations or changes to favourites.

**Location** — New libraries use Documents\BLANDA 2.0\Presets. If that folder is absent, BLANDA can keep using Documents\BLANDA 1.1\Presets in place. Keep your library backed up separately from the plug-in.

**Try this** — Star a preset, filter by Favourites and choose Save search. Use Clear and recall your search from the sidebar.

### Takes A–Z & history

**Compare two takes** — The header shows your reference and comparison. Start with B+ to copy A and play B. Click either letter to switch. Only one sound plays at a time. Identical sound settings preserve held notes. A different patch restarts them and clears effect tails.

**Pin reference** — Open Takes and select a letter to play it. Pin reference fixes it on the left. Choose another take to put it on the right. Done returns to the instrument. A dot marks edits.

**Duplicate and New random take** — Duplicate copies the active sound to the first free letter. New random take makes a copy and runs the generator with your current family, links and locks. Unlock at least one layer. At 26 takes, save the set before removing a take to free a letter.

**Rename and Delete** — Enter a name and click Rename or press Enter. Delete removes a working take and its undo history after confirmation. Other letters stay in place. To save these changes together, choose All takes in a new preset or explicitly replace the whole saved preset.

**Build from Takes** — Select a starting take for the macros, Chaos, gain, voice count and overall character. Choose a donor for each matching layer and for FX. Create adds a new take without changing the sources. A layer brings its engine, seed, local variation, tuning, controls and on/off state. Choose at least one active layer. Shared settings can change how a layer sounds.

**What follows FX?** — The FX donor supplies the effects, Width, Sync, FX Link, SAT memory and effect locks. Live tails are not copied. Save the finished take. A base seed alone cannot rebuild a combination.

**Undo and Redo** — Each take keeps up to 24 edits. A drag counts as one step. Editing clears redo for that take. Sound Undo cannot recover deleted takes or overwritten files.

**Save and recall** — Save all takes to keep names, letters, the comparison pair and the active sound together. Load all restores the set. Save current take to create a separate sound. A host project also remembers unsaved edits. Undo histories start fresh on reopening. Older single sounds and A/B projects open with their original slots.

**Try this** — Pin A. Create B, C and D with New random take. Choose L1 from A, L2 from B, L3 from C and FX from D. Create E and switch between A and E.

### Sound display & MIDI

**Mix and L1–L3** — Mix shows the final output. Select an active layer to inspect its signal before shared effects. This changes only the display. You still hear all active layers.

**Depth** — Read low to high frequencies from left to right. Higher peaks indicate stronger components. The newest spectrum is at the front.

**Layers** — Compare three pre-FX signals and the final mix. The pre-FX taps include the layer filters, volume and pan.

**Trails and Pause** — Trails shows three seconds of levels, note starts and releases. Pause freezes the graph while audio and wheel indicators keep going. Switching views resumes the graph.

**Pitch Bend** — Drag PITCH up or down by up to two semitones. Release to return to centre. Hold Shift for fine control on either wheel. You can also use the arrow keys.

**Modulation · CC1** — Drag MOD from 0 to 127. It stays where you leave it. Double-click to reset. Vibrato depends on the engine. PM has no direct CC1 vibrato.

**Automation** — Both wheels follow incoming MIDI across channels, even with the graph paused. Mouse gestures play locally and send no automation to the host. For playback, record pitch bend and CC1 on your MIDI track. Incoming messages can take over during a drag.

**Try this** — Hold a SUB note. Bend up, return to centre and raise CC1 slowly. Pause the graph and try again.

### Interface & shortcuts

**Four layouts** — Studio Console is the default. Soundscape gives the graph more room. Modular Synth groups the controls into modules. Performance uses tabs for layers and effects. Changing layout leaves the sound intact.

**Size and navigation** — Use the percentage menu for 60%, 75%, 100%, 120% or 150%. Drag the window edge for a custom size where supported. In the layout menu, use ↑ and ↓ to explore, Enter to choose and Esc to cancel.

**Edit a knob** — Drag vertically, scroll or use the arrow keys. Hold Shift for finer steps. Double-click Gain, Width, Pan or a macro to reset it.

**Keyboard** — Tab and Shift+Tab move focus. In a preset list use ↑ or ↓ to inspect, Enter to load or Delete to request removal. In Base seed use Ctrl+C or Ctrl+V, Enter to load and Esc to cancel. Your host may reserve some keys.

**Help and preferences** — Open ? and choose Split to view the graph alongside help. Expand gives more reading space. Guide searches chapters and controls. Click the BLANDA logo at the top or WISEMAN at the bottom to open About directly. You can also select About in Guide to see the version, licence and privacy details. In About, Join Discord opens the community invite in your default browser. Switch Hover tips in Guide. Turn Animations off in the library to stop roll effects and wheel smoothing. In the search box, type one or more words. Use ↓ to select a chapter and Tab to reach its links. Esc clears the search before closing the guide.

**Try this** — Use Tab to reach a knob, then hold Shift and press ↑. Open Expert to check the value.

### Troubleshooting

**No sound** — Check the instrument track, incoming MIDI, audio output and Gain. Enable at least one layer, raise VOL and open LP. Lower HP. For a slow attack, hold a note.

**No movement** — Check that your host sends Pitch Bend or MIDI CC1 to this instrument. Try a slow sweep. A stopped display can be resumed with Play. Wheel values update independently of graph Pause.

**No change on ∞** — Check the layer locks. A partial roll can change a silent layer. Open all layer padlocks to use Family and Next ∞. Check Link and the small knob locks if a section stays fixed.

**Missing presets** — Clear filters and check the folder, Favourites and search. A new library starts empty. If you have an older bank, keep it in place. Avoid creating a second empty bank over an existing setup.

**Different sound** — Confirm the seed, recipe, version, effects, Sync, tempo and wheel positions. A number cannot recall local variations or edits. Use a full preset. Older sounds, especially FM parts, may differ. Work on project copies and render important tracks before migration.

**Older files** — Numbers below 100000000 remain readable. Missing high digits start at zero. XML with just a seed recalls a starting point. Older builds may drop new fields or the second version when saving. Update BLANDA if a file uses a newer format.

**Missing plug-in or editor** — Use a Windows x64 VST3 host. Keep one copy in a scanned folder, restart the host and rescan instruments. Check the Visual C++ x64 Redistributable. If the editor fails, install or repair Microsoft Edge WebView2 Evergreen Runtime and restart the host.

**Try this** — If an effect seems silent, raise its mix first. For example, turn up Reverb before adjusting Room.

## Version notes

Version 2.0 · Preset format 2 · Recipe 13. Older format 1 presets are supported.

</details>

## Windows privacy notice

BLANDA's Windows editor uses the separately installed Microsoft Edge WebView2 Runtime. It includes Microsoft Defender SmartScreen, which collects and sends information about your use to Microsoft. See the [Microsoft Privacy Statement](https://aka.ms/privacy) and [SmartScreen in Microsoft Edge](https://learn.microsoft.com/en-us/microsoft-edge/privacy-whitepaper#smartscreen).

WebView2 also sends required diagnostic data. Optional diagnostics follow your Windows settings under **Privacy & security → Diagnostics & feedback**. See [Data and privacy in WebView2](https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/data-privacy). These Microsoft services are separate from BLANDA. Please share this notice with anyone who receives a copy.

## Licence

Copyright © 2026 Shaun Wiseman. BLANDA is free software under the GNU Affero General Public License, version 3 only (AGPL-3.0-only). You can use, study, modify and redistribute it under the [licence](LICENSE). It is provided without warranty, to the extent permitted by law. Third-party components retain their own licences. BLANDA uses JUCE under its AGPLv3 option.

Click the **BLANDA** logo or **WISEMAN** to open **About**, then choose **Read the licence** for the full licence offline. Choose **Notices & privacy** on the same tab to see third-party terms and the Windows privacy notice. When redistributing the Windows binaries, provide the corresponding application and build sources at the same download location without an extra charge. See [the build guide](BUILD.md).

You can release your own music made with BLANDA, including commercial recordings, without paying a BLANDA royalty. Your own music and ordinary preset data do not inherit the software licence just because you used the instrument.

[Build from source](BUILD.md) · [Third-party notices](Notices/) · [Wiseman on GitHub](https://github.com/Visemannen)

## Credits

<img src="docs/vst-compatible.png" width="94" alt="VST Compatible">

VST is a registered trademark of Steinberg Media Technologies GmbH.

This software is based in part on the work of the Independent JPEG Group. See Notices & privacy in the instrument or the Notices folder in the source for component licences and acknowledgements.
