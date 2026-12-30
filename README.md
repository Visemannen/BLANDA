# BLANDA 2.0

[**Join the Discord server**](https://discord.com/invite/PeJfSu767P) · [Wiseman on GitHub](https://github.com/Visemannen)

Share a seed, swap presets and talk about sound design.

Free and open source under [GNU AGPL version 3](LICENSE). See [building from source](BUILD.md) and [third-party notices](Notices/).

<img src="docs/vst-compatible.png" width="94" alt="VST Compatible">

Version **2.0** · Preset format 1 · Recipe 13

BLANDA 2.0 is a free VST® 3 synthesizer for Windows x64. Pick a family and press **∞ BLANDA** to hear three layers drawn from five synth engines. Keep a bass you like, roll a new texture over it and switch between A and B while you play. Share a seed for the starting sound or a preset for the finished patch. You can also build a standalone application from source.

![BLANDA in Studio Console view](docs/blanda.png)

## Windows privacy notice

BLANDA's Windows editor uses the separately installed Microsoft Edge WebView2 Runtime. It includes Microsoft Defender SmartScreen, which collects and sends information about your use to Microsoft. See the [Microsoft Privacy Statement](https://aka.ms/privacy) and [SmartScreen in Microsoft Edge](https://learn.microsoft.com/en-us/microsoft-edge/privacy-whitepaper#smartscreen).

WebView2 also sends required diagnostic data. Optional diagnostics follow your Windows settings under **Privacy & security → Diagnostics & feedback**. See [Data and privacy in WebView2](https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/data-privacy). These Microsoft services are separate from BLANDA. Please share this notice with anyone who receives a copy.

## Licence

Copyright © 2026 Shaun Wiseman. BLANDA is free software under the GNU Affero General Public License, version 3 only (AGPL-3.0-only). You can use, study, modify and redistribute it under the [licence](LICENSE). It is provided without warranty, to the extent permitted by law. Third-party components retain their own licences. BLANDA uses JUCE under its AGPLv3 option.

Open **? → Guide → About → Read the licence** for the full licence offline. Choose **Notices & privacy** on the same tab to see third-party terms and the Windows privacy notice. When redistributing the Windows binaries, provide the corresponding application and build sources at the same download location without an extra charge. See [the build guide](BUILD.md).

You can release your own music made with BLANDA, including commercial recordings, without paying a BLANDA royalty. Your own music and ordinary preset data do not inherit the software licence just because you used the instrument.

## System requirements

Use Windows x64 with the Microsoft Edge WebView2 Evergreen Runtime and the [Microsoft Visual C++ x64 Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist/). The standalone application works without a DAW. BLANDA uses a local interface and has no BLANDA account, online activation or subscription. Windows and its runtime components can check for updates separately. Windows 11 normally includes the Evergreen Runtime. If the editor cannot start, update or repair the stable Runtime in its default location and restart your host. Microsoft supplies the Runtime separately under its own terms.

Back up projects before upgrading. Keep only one copy with the same class ID in plug-in scan folders. Keep preset folders in place.

## Install BLANDA 2.0

Choose one [Windows x64 download](https://github.com/Visemannen/BLANDA/releases/tag/v2.0). Both contain the same plug-in. Close your DAW first. Check custom scan folders for duplicate copies.

- **Install BLANDA.exe** opens the Windows setup wizard. Approve the administrator prompt to install for all users. Select **Next**, read the requirements and notices, then review **Ready to Install**. Select **Install** and then **Finish**. The instrument goes in the system VST3 folder. On a first installation there is no backup question.
- **BLANDA.vst3** is the same plug-in for manual installation. Copy it to `C:\Program Files\Common Files\VST3`. Back up any existing copy outside your scan folders before replacing it.

The wizard uses Microsoft .NET Framework 4 and checks for Visual C++ and WebView2 before installation. No development tools are needed. If you cancel the Windows permission prompt, setup exits before installing BLANDA.

For a manual installation on just your account, use `%LOCALAPPDATA%\Programs\Common\VST3\BLANDA.vst3` only if your host scans that folder. For Reason, use the system folder above. Keep one copy.

Both files are unsigned. Compare the SHA-256 digest with the published checksums before use. Windows may show a warning or block an unknown application. Only use files from a trusted source.

Restart your host and rescan instruments. If your host requires a VST3 bundle, use the full bundle from a source build in place of the single file.

## Update, restore or uninstall

Close your audio host and run **Install BLANDA.exe** again. If setup recognises an existing version, including a matching manual installation, the **Automatic backup** page asks whether to keep it. Choose each time. Neither option is preselected.

- **Yes** saves the previous plug-in in a new folder under `C:\Program Files\Common Files\BLANDA Backups`. Setup verifies the copy and shows the path when it finishes. If setup cannot save it, the replacement stops.
- **No** replaces the recognised plug-in without keeping a backup. Setup creates no BLANDA Backups folder and leaves any older backups alone. Temporary recovery files are cleared after a successful installation. Choose **Yes** if you might need the old version.
- **Review your choice** on the next page. Use **Back** to change it or **Cancel** to leave before installation. The same choice applies to a recognised 1.1 or preview bundle, including its metadata. Projects and presets are separate. Save them yourself before upgrading.
- **If setup stops**, close the host and retry. Setup checks the shared VST3 folder and tries to check the desktop and setup accounts. It stops for a conflicting BLANDA copy or an unsafe destination. It skips unrelated folder links and may miss copies in inaccessible folders. Check extra scan folders and other accounts separately. Leave other plug-ins in place. If setup reports recovery files after an interruption, check the path shown and keep the previous version safe before retrying.
- **Uninstall** from **Windows Settings → Apps → Installed apps → BLANDA 2.0 (VST3)** and confirm. Setup checks the installed plug-in before removal. Projects, presets and saved backups stay in place. If you only copied the VST3 manually, close the host and remove that file yourself.
- **Restore** a saved version with your host closed. Uninstall the current version first, then copy one saved .vst3 file or complete .vst3 folder back into the system VST3 folder. Rescan instruments before opening a copy of your project.

## Get started

Play a chord, choose a family and press **∞ BLANDA**. If you like the sound, select **B+**. This creates a copy and switches to B. Try **Roll** in the effects section, then switch between **A** and **B**. To keep both sounds in one preset, select Save and choose **Both versions**.

## Find your way around

- The layout menu opens inside the panel. **Studio Console** is the default. **Soundscape** gives the display more room. **Modular Synth** groups the controls into modules. **Performance** puts layers and effects on separate tabs. Switching layouts preserves the sound.
- Select **?** and hover over a control or focus it with the keyboard. Choose **Expert** for technical detail or **Basics** for a short explanation. **Split** keeps the display visible. **Expand** uses that area for reading. **Guide** opens the topic list. Choose **About** for the version, licence and privacy information. The controls remain live during help, so clicking a button still performs its action.
- Drag vertically, use the mouse wheel or use the arrow keys. Hold Shift to make smaller changes.
- In the display, **Mix** follows the master output. Layer signals are taken before shared effects. **Depth** shows the spectrum over time, **Layers** compares signals, and **Trails** shows levels and note activity. Pause freezes the display only.

## Control the next sound

**Keep a layer you like.** Turn on L1, L2 and L3. Close the small padlock beside the L1 arrow, then press **∞ BLANDA**. L1 stays the same while L2 and L3 get new sounds. Lock two layers to change just one. If all three are locked, open a padlock to roll again. **Undo** restores the whole roll in one step.

**With a layer lock closed**, only unlocked layers change engine, tone, attack, release and filters. An off layer can get a new sound but stays off. The base seed, family, on/off switches, volume, pan, macros and FX stay put. Shared effects still process the new mix. Save a preset to keep your changes and locks. Copying the number only shares the base sound.

**With every layer lock open**, ∞ creates a new base sound. L1 starts every time. **Next ∞** chooses whether L2 and L3 start. **Link** includes macros or FX in a full roll. Your family, Next ∞ and Link choices apply again when all layer locks are open.

**The circular arrow** rolls one active, unlocked layer. The dot on the arrow marks a local variation. The padlock protects a layer from random rolls. You can still edit, automate or load a seed or preset. Loading a sound can replace locked layers.

**Lock a knob.** Click the small padlock beside any macro or effect. A closed gold lock keeps that value fixed during both **∞ BLANDA** and the section’s **ROLL**, even when Link is on. Gain never changes during rolls, so it has no lock.

Try locking Reverb, then press **ROLL** in Effects. The Reverb amount stays fixed while Room and Damp can change. Locked knobs still respond to manual edits and automation. A seed or preset can replace their values. Save a preset to keep the locks with the sound.

**Chaos** changes how the sound behaves. It never picks the seed. **Drive** adds saturation. Click **SAT ON** to hear the sound with Drive at zero, then click **SAT OFF** to restore the amount. Small nonzero settings display as **<1%**. **Sync** sets delay time and chorus rate to musical divisions.

## Share an idea or a finished sound

**Copy seed** copies digits only. There are one billion base seed numbers from 0 to 999999999. A number identifies a recipe. Some recipes sound similar. Include the version and recipe number when sharing. If a recipient cannot open a newer recipe, update BLANDA.

- Focus **Base seed**, type up to nine digits and press Enter. You can also paste with Ctrl+V or the paste button. Groups such as 123 456 789 and 123,456,789 work. Esc cancels an unfinished entry. If the clipboard is unavailable, select the field and use Ctrl+C or Ctrl+V.
- Loading a number resets the layers and macros and restores the recipe effects with Sync off. L1 and L2 start on, L3 starts off. Gain, family choice, Next ∞, links and knob locks stay local. Layer locks still apply to the next roll. Undo reverses the load in one step.
- To try a new body through your existing effects, focus the number, check **Keep my FX**, then paste or press Enter. This one load keeps all eleven effect controls, effect and Chaos models, Chaos, Width, Sync and SAT memory. Someone else loading the same number may hear a different result.
- Local rolls and edits leave the base number in place. Use a preset to send the full sound.

## Export and import

1. Open Save. Name the sound and add optional tags. **Export current sound…** takes a copy including unsaved edits. Choose **Both versions** before exporting an A/B pair. Choose a new filename ending in .blanda. Export leaves the library and Edited status unchanged.
2. In the library, **Export preset…** copies the selected saved file, including both versions of a pair. It ignores later edits. Check the name in the confirmation.
3. Choose **Import preset…** and select one or several .blanda or older XML files. Review each name, family, number, version and tags. Choose a destination and optional favourite. A name in use gets a suggested suffix. **Add copies** keeps existing files and your playing sound. Review any skipped files, then use **Try in B** or load the imported pair.
4. Presets include layer switches, mixer controls, local seeds, macros, FX, models, Gain, Sync, locks, generation settings and the previous Drive amount behind SAT OFF. The active side belongs to the project. Host tempo, automation, MIDI performance, undo history, notes and effect tails are outside the file. Match playback conditions when comparing two systems.

## Older material

Use copies of older projects and save under a new name. Older material may sound different, particularly FM parts. Render irreplaceable tracks with the original build before migration. Numbers below 100000000 remain readable. Older banks keep their scale and missing high digits start at zero. XML with just a seed recalls a starting point. Missing edits cannot be recovered. An older build may drop new fields or the second version when saving.

## Compare and recover

Each slot keeps up to 24 edits. One drag makes one step. **Undo** and **Redo** act on the selected slot. A new edit clears that slot's redo stack. Host automation does not create edit steps. The arrow between A and B copies the active sound over the other slot and clears the destination history.

Identical sound settings preserve sounding notes. Switching to different patches restarts held notes and clears effect tails. Only the active slot plays. When both slots are identical, the copy arrow is disabled.

Saving the host project keeps both versions and the active slot. Opening it again starts fresh undo histories. An older project opens on A. Save a separate preset to use the sound in other projects.

## Build a library

Open the preset name. If the library is empty, choose **Save your first sound**. Give it a name and optional comma-separated tags. **Edited** means you have unsaved changes. A base seed alone cannot reproduce every edit.

1. Search for a name, tag, folder or seed. Combine active engines with **Match all** or **Match any**. Selecting several tags requires all of them. **More filters** covers the number of enabled layers, Texture type, Sync and ranges for Drive, Chorus, Phaser, Delay, Reverb, Chaos and Width. A switched-on layer at zero volume counts as enabled. Missing amounts in older presets cannot match a restricted range.
2. Select a row to inspect it silently. The coloured curves illustrate the layers. Bars show saved settings, not measured audio. A crossed-out engine belongs to a disabled layer. **Find similar** ranks other sounds by family, enabled engines, layer count and effect values. It cannot predict how two sounds will feel when played.
3. Double-click or press Enter to load one version into the active slot. **Try in B** changes B and leaves A intact. In a saved pair, **Inspect A** and **Inspect B** choose the version to examine. **Load both versions** replaces both slots after confirmation and starts on the inspected side. Use Undo in each slot to recover its previous sound.
4. The arrows and random preset button follow the results. **Clear** removes filters without changing the sound. **Save search** keeps the criteria in the local editor profile. Recent sounds and animation preferences are local too. Changes to the library can change search results.

Save uses the **current sound** by default. When A and B differ, you can choose **Both versions** instead. **Update** targets the loaded preset even when another row is selected. Updating a pair with a single sound removes its other saved version. Check the name and versions in the confirmation. If the file changed on disk, save as new or reopen the library and reload it.

Drag a preset onto a folder to move it. **Rename / move** also edits tags. Changes to files, tags and favourites are separate from sound edits. Undo cannot reverse file operations. Turn **Animations** off in the library for a quieter interface. The live sound display has its own Pause button.

New libraries use `Documents\BLANDA 2.0\Presets`. If BLANDA finds a compatible older library and the new folder does not exist, it keeps using that library in place.

## What is new in BLANDA 2.0

BLANDA 2.0 brings nine-digit seeds, new voicings across eleven families, pre-screened quick choices, Keep my FX, SAT memory and .blanda exchange for single sounds and pairs.

It also introduces four layouts, contextual help, a searchable preset library, A/B comparison, per-slot undo and redo, Soundscape, new generator and effects processing, and expanded control over the three layers.

## Credits

VST is a registered trademark of Steinberg Media Technologies GmbH.

This software is based in part on the work of the Independent JPEG Group. See Notices & privacy in the instrument or the Notices folder in the source for component licences and acknowledgements.
