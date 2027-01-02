<h1 align="center">drip</h1>

<p align="center"><b>A small synthesizer with four big engines and a drop who sings along.</b><br>
754 sounds · a fat mono synth · a drum machine with 12 kits · a chord machine · a groove box with 108 patterns · whole songs, written with blocks · a parrot who sings what you say · 9 skins · MIDI · a desktop app and a plugin (VST3, Audio Unit, CLAP), written in <a href="https://blood-lang.org">Blood</a></p>

<p align="center"><a href="https://github.com/jondot/dripsynth/raw/main/media/drip.mp4"><img src="media/drip.webp" width="800" alt="drip playing a tune in four of its skins, then opening its library of sounds"></a></p>

<p align="center"><b><a href="https://github.com/jondot/dripsynth/raw/main/media/drip.mp4">▶ Get the video with sound</a></b> (35 seconds, 6 MB)<br>
Every sound in the song is drip: 15 of them, mixed together.</p>

<p align="center"><b><a href="https://jondot.github.io/dripsynth/">▶ Play drip in your browser</a></b></p>

<p align="center"><b><a href="https://github.com/jondot/dripsynth/releases/latest">⬇ Download drip</a></b><br>
<b>App:</b> <a href="https://github.com/jondot/dripsynth/releases/latest/download/drip-mac-installer.pkg">Mac</a> · <a href="https://github.com/jondot/dripsynth/releases/latest/download/drip-app-windows.zip">Windows</a> · <a href="https://github.com/jondot/dripsynth/releases/latest/download/drip-app-linux.tar.gz">Linux</a><br>
<b>Plugin:</b> <a href="https://github.com/jondot/dripsynth/releases/latest/download/drip-mac-installer.pkg">Mac</a> · <a href="https://github.com/jondot/dripsynth/releases/latest/download/drip-windows.zip">Windows</a> · <a href="https://github.com/jondot/dripsynth/releases/latest/download/drip-linux.zip">Linux</a></p>

Two of its engines play together, with a big slider that morphs between them:

- **glass** is FM: six sine operators, 32 ways to wire them, eight voices from electric piano to bells and brass.
- **velvet** is analog: saw, pulse, sub and noise into a soft four-pole filter, then a wide two-speed chorus.

Two more take over the same knobs when you pick one of their sounds:

- **wave 88** stacks up to four waves, such as piano, strings, choir and flute, into one sound.
- **mono 70** is one fat voice: three oscillators pushed into a singing four-pole filter.

Around them are a sequencer, an arpeggiator, chords, echo and reverb. What you see first stays small and simple, and everything deeper is behind two buttons on the case: the one in the top right corner, and the small arrows at the end of the pattern.

<p align="center"><img src="media/menu.jpg" width="720" alt="The menu: synth, mono, chords or drums, a row of skins, and buttons for sounds, advanced, and keyboard and midi"></p>

The corner button opens the menu. Choose **synth**, **mono**, **chords** or **drums**, pick a skin, or go on to the sounds, the advanced pages, or the keyboard and MIDI settings.

## Listen

One sound from each synth bank, straight out of one drip. The wave bank, the mono synth and the drum machine have clips of their own further down. Press a picture to download its clip (under 1 MB each).

<table>
<tr>
<td align="center" width="25%"><a href="https://github.com/jondot/dripsynth/raw/main/media/drip-bank.mp4"><img src="media/drip-bank.jpg" alt="Clip of drip: rainy arcade, and the big slider"></a><br><b>drip</b><br>rainy arcade, and the big slider</td>
<td align="center" width="25%"><a href="https://github.com/jondot/dripsynth/raw/main/media/fm-83.mp4"><img src="media/fm-83.jpg" alt="Clip of fm 83: e.piano 1"></a><br><b>fm 83</b><br>e.piano 1</td>
<td align="center" width="25%"><a href="https://github.com/jondot/dripsynth/raw/main/media/poly-84.mp4"><img src="media/poly-84.jpg" alt="Clip of poly 84: moving strings"></a><br><b>poly 84</b><br>moving strings</td>
<td align="center" width="25%"><a href="https://github.com/jondot/dripsynth/raw/main/media/pocket.mp4"><img src="media/pocket.jpg" alt="Clip of pocket: paperclip"></a><br><b>pocket</b><br>paperclip</td>
</tr>
<tr>
<td align="center" width="25%"><a href="https://github.com/jondot/dripsynth/raw/main/media/chip.mp4"><img src="media/chip.jpg" alt="Clip of chip: hero theme"></a><br><b>chip</b><br>hero theme</td>
<td align="center" width="25%"><a href="https://github.com/jondot/dripsynth/raw/main/media/neon.mp4"><img src="media/neon.jpg" alt="Clip of neon: neon runner"></a><br><b>neon</b><br>neon runner</td>
<td align="center" width="25%"><a href="https://github.com/jondot/dripsynth/raw/main/media/beats.mp4"><img src="media/beats.jpg" alt="Clip of beats: kit neon night"></a><br><b>beats</b><br>kit neon night</td>
<td align="center" width="25%"><a href="https://github.com/jondot/dripsynth/raw/main/media/more-fm.mp4"><img src="media/more-fm.jpg" alt="Clip of more fm: harp 1 b"></a><br><b>more fm</b><br>harp 1 b</td>
</tr>
</table>

## Install the app

The app needs no music program and no browser. It plays through your loudspeakers, hears any MIDI keyboard you plug in, and comes back as you left it.

- **Mac:** open [`drip-mac-installer.pkg`](https://github.com/jondot/dripsynth/releases/latest/download/drip-mac-installer.pkg). It installs the app and the plugins. Apple hasn't checked it, so your Mac stops it the first time: press **Done**, open **System Settings**, then **Privacy & Security**, scroll down and press **Open Anyway**. The app is then in the Applications folder inside your home folder, and Spotlight finds it.
- **Windows:** unpack [`drip-app-windows.zip`](https://github.com/jondot/dripsynth/releases/latest/download/drip-app-windows.zip) and open `drip.exe`, or `drip-arm64.exe` on a computer with an ARM processor. If a blue window says that Windows protected your PC, press **More info**, then **Run anyway**.
- **Linux:** unpack [`drip-app-linux.tar.gz`](https://github.com/jondot/dripsynth/releases/latest/download/drip-app-linux.tar.gz) and run `./install.sh`. That puts drip among your programs, and `./install.sh remove` takes it away again.

It needs macOS 15, 64-bit Windows, or Linux with X11 or XWayland and glibc 2.34.

## Install the plugin

**On a Mac**, [`drip-mac-installer.pkg`](https://github.com/jondot/dripsynth/releases/latest/download/drip-mac-installer.pkg) puts every kind in its folder, along with the app.

**By hand**, on any system: unpack the download, copy one kind of plugin to its folder, then scan for plugins in your music program. They all sound and look the same, so take the one your program knows:

| Kind | File | For |
|---|---|---|
| VST3 | `drip.vst3` (a folder, copy it whole) | Most programs |
| Audio Unit | `drip.component` | Logic, GarageBand and MainStage, on a Mac |
| CLAP | `drip.clap` | Bitwig, REAPER, FL Studio and others |

| System | Folders | Needs |
|---|---|---|
| Windows | `C:\Program Files\Common Files\VST3` or `…\CLAP` | Intel, AMD or ARM, 64-bit |
| Mac | `VST3`, `Components` (for the Audio Unit) or `CLAP` in `~/Library/Audio/Plug-Ins` | macOS 15, Apple silicon or Intel |
| Linux | `~/.vst3` or `~/.clap` | Intel, AMD or ARM, 64-bit, X11, glibc 2.34 (Ubuntu 22.04 or newer) |

On Windows and Linux there are two `drip.clap`: the one in `clap-x86_64` is for Intel and AMD, the one in `clap-arm64` for ARM.

If your program asks for a "VSTi", that is a VST that makes sound from notes, and drip is one. The Audio Unit also comes as **drip (drums apart)**, with an output for each kind of drum. It has no sidechain input yet.

If a Mac won't load a copy you put there by hand, run `xattr -cr` on it, such as `xattr -cr ~/Library/Audio/Plug-Ins/VST3/drip.vst3`.

## Play

The keys `a` to `'` play notes, with the sharps on the row above. `z` and `x` change octave, and the space bar starts the pattern. On a touch screen, play with as many fingers as you have.

The switch on the case has three places: **solo** is you and one sound, **groove** brings the band, and **song** is where you write a whole song.

## The library

<p align="center"><img src="media/library.jpg" width="720" alt="The library: banks along the top, kinds of sound below, and 72 sounds on a page"></p>

Press **sounds** in the menu, or the three lines next to the name on the screen, to open it. Click a sound to load it and hear it, and pick a bank or a kind of sound at the top. **knobs** holds the settings that have no knob on the panel, such as wave shape, trills, pitch bends and bit crushing.

| Bank | Sounds | What is in it |
|---|---|---|
| **drip** | 16 | drip's own, each with a pattern |
| **fm 83** | 128 | The factory sounds of the best-known FM keyboard of 1983: pianos, basses, bells, brass, effects |
| **poly 84** | 128 | The factory sounds of a much-loved polysynth of 1984: strings, pads, brass, sweeps |
| **pocket** | 48 | Small, odd and friendly, like a toy you keep in a coat |
| **chip** | 64 | Old consoles and home computers: square leads, fast arps, coins and jumps |
| **neon** | 48 | Chiptune meets synthwave: big leads, rolling basses, glitches, city pads |
| **beats** | 48 | 12 drum kits and 36 single drums and effects |
| **more fm** | 77 | Later sounds for the same FM keyboard, without those that nearly repeat one in **fm 83** |
| **mono 70** | 97 | Basses, leads, brass, drums and odd noises for the mono synth: 44 from the patch sheets of the best-known mono synth of the seventies, and 53 of drip's own |
| **wave 88** | 100 | Layered waves in the manner of the late eighties: house piano, club organ, glassy pads, choirs, strings, flutes and basses, all made for drip |

The fm and poly sounds use the settings of the original factory sounds, and have their own voices inside drip that follow the originals: whole-number envelopes and levels for fm, and a filter, envelope and chorus with the right curves for poly. They were tuned against open source versions of both keyboards, not against the keyboards themselves. The mono sounds set the knobs as the old patch sheets do, on an engine written for drip from published descriptions and measurements of the original. Six of them were adjusted by hand. The wave sounds copy nobody's: every wave is worked out by drip while it starts, and nothing is sampled. The hiss of the old hardware is left out, and sounds that would ring for ever fade after you let go.

**songs** holds 36 short ones that are ready to go: a beat, a bass line and chords, and a sound for you on top. Pick one and the band starts.

A sound keeps its place in the list for good, so songs you save keep working.

## The sequencer

<p align="center"><img src="media/sequencer.jpg" width="720" alt="The sequencer: a grid of notes with their loudness below"></p>

Press the small arrows at the end of the pattern. Tap the grid to add a note, drag it to move it, and pull its end to make it longer. A pattern can have up to 64 steps.

The strip below sets how loud each step is. Tap its name for the chance that a step plays, repeats, and slides. **drag midi** gives you the pattern as a MIDI file: drag it into your song from the plugin, or save it from the app.

## The wave bank

<p align="center"><a href="https://github.com/jondot/dripsynth/raw/main/media/wave.mp4"><img src="media/wave.webp" width="720" alt="Opening the library at wave 88, playing a house piano, turning a layer of an organ up and down, and playing a glassy pad"></a><br>
<b><a href="https://github.com/jondot/dripsynth/raw/main/media/wave.mp4">▶ Get the clip with sound</a></b></p>

Pick any sound from **wave 88**. Each is made of up to four waves on top of each other, and the first sliders of **velvet** become their levels, **1** to **4**. Move one and the screen shows which wave it is. The filter, envelope, echo and everything else work as they always do.

## The mono synth

<p align="center"><a href="https://github.com/jondot/dripsynth/raw/main/media/mono.mp4"><img src="media/mono.webp" width="720" alt="drip turning into a mono synth: the drop becomes a whale, a bass line plays while the filter opens, the whale sets something up on its phone, and the panel puts on its walnut skin"></a><br>
<b><a href="https://github.com/jondot/dripsynth/raw/main/media/mono.mp4">▶ Get the clip with sound</a></b></p>

Choose **mono** in the menu, or pick a sound from the **mono 70** bank. The panel stays where it is, in whatever skin you like, and its knobs take on new jobs. The drop turns into a whale. **synth** brings the drop back.

- **Oscillators.** Three, each with six waves and six ranges: click a button to step through them. **sync** ties the second to the first, and with **keys** off the third leaves the keyboard and moves the others instead.
- **Mixer.** Turn it up and it starts to growl. **fb** sends the output back in, for more growl.
- **Filter.** The long slot at the top is the cutoff. Turn **res** up and it sings by itself. With **keys** all the way up you can play it like a fourth oscillator. As on the old ones, more resonance means less bass.
- **Two contours**, one for the filter and one for loudness. They start again only when you lift your fingers, so notes you tie together flow into each other. **fade** lets notes ring after you let go.
- **touch** and **punch** make the tone and the loudness follow how hard you play.
- **age** makes the oscillators drift and disagree a little, like old parts warming up.

**advanced** has a page for all of it, with a picture of the filter you can drag. The echo, space, arpeggiator and steps from the rest of drip work here too.

## The drum machine

<p align="center"><a href="https://github.com/jondot/dripsynth/raw/main/media/drums.mp4"><img src="media/drums.webp" width="720" alt="drip turning into a drum machine: the drop becomes a bunny, a beat plays, and hands add hits to it"></a><br>
<b><a href="https://github.com/jondot/dripsynth/raw/main/media/drums.mp4">▶ Get the clip with sound</a></b></p>

Choose **drums** in the menu. The whole panel turns into a drum machine, and the drop turns into a bunny. **synth** brings the drop back, and each side keeps what you made.

- **Pads.** Play them with the mouse or the keys `z x c v`, `a s d f` and `q w e r`. The last pad, `r`, picks a roll: then hold any pad and it repeats in time.
- **Grid.** Eleven drums, sixteen steps. Click for a hit, or drag to paint a row. **m** and **s** mute a drum or play it alone.
- **Step keys.** The big keys at the bottom edit the drum you picked. Choose **hit**, **repeat**, **chance** or **nudge**, then drag a key up or down.
- **Eight patterns**, `a` to `h`, or the keys `1` to `8`. Click the numbers above the grid to make one shorter. **chain** plays up to sixteen of them in a row.
- **Record.** Press the red dot, press play, and what you play is written into the grid.
- **Knobs.** Eight for the drum you picked, and seven for the whole machine: drive, squash, two for echo, room, human and volume.
- **Help.** **dice** makes up a beat, **tap** takes your tempo, **copy** and **paste** move a pattern, and **midi** gives you the beat as a file.

There are 12 kits and a set of ready beats on the screen. In the plugin the beat follows your song, and every drum can still have its own output.

## The chord machine

<p align="center"><img src="media/chords.jpg" width="720" alt="The chord machine: an octopus on the screen, kinds of chord, rhythms and a harp of sixteen strings"></p>

Choose **chords** in the menu. One key plays a whole chord, and the octopus strums it in one of eight rhythms, from a slow hand to bossa and disco. Leave the kind on **key** and every chord fits, or pick major, minor, a seventh and so on. Next to it is a harp: slide over its sixteen strings and they are always in tune with the chord you hold.

## The groove box

<p align="center"><img src="media/groove.jpg" width="720" alt="drip as a groove box: a bunny, a whale and an octopus play a beat, a bass line and chords while the drop sings along, above a row of twelve pattern keys"></p>

Press **groove** on the case and the drop gets a band: a bunny on the beat, a whale on the bass and an octopus on the chords. You play on top. **solo** brings the synth back as it was.

- **Twelve keys.** Four beats, four bass lines and four chord patterns, each with its shape drawn on it. Tap one and it plays, tap another and it changes on the next bar, tap it again and it stops. The keys `1` to `=` do the same.
- **They listen to each other.** The bass follows the chords, whichever two you put together.
- **More patterns.** The arrows at the end of each four open the whole list: 36 for each player. Pick one and it goes on the key. There you also change the sound, how loud it is, and the tune.
- **Your own.** **record** loops while you play a bass line or chords on the keys, and every note stays. **make a beat** takes you to the drum machine, and **done** brings your beat back to its key.
- **Keep and share.** What you make is kept under **yours**, in every song. **share** gives you a small `.drip` file, and **open a file** brings one in. You can drop one on drip too.

## Write a song

<p align="center"><img src="media/song-blocks.jpg" width="720" alt="A whole song on one sheet: four players on the left, and a row of coloured blocks for each of them"></p>

Turn the switch to **song**. The bunny, the whale, the octopus and the drop each have a row, and every block in it is a few bars that they play. Six songs are there to play, take apart and change, and **an empty song** starts from nothing.

It is always the same song. You choose how to look at it:

<table>
<tr>
<td align="center" width="50%"><img src="media/song-dive.jpg" alt="Inside one block, with its notes as coloured bars"><br><b>blocks</b><br>The whole song. Pull a block to move it, pull its edge to repeat it, tap it to go inside and change the notes. Every note fits the chord or the scale.</td>
<td align="center" width="50%"><img src="media/song-roll.jpg" alt="The roll view"><br><b>roll</b><br>A paper roll that comes out of the keys. Every hole is a note above the key that plays it. Play, and your notes go on the paper. Tap to add one or take it away, pull its end to make it longer.</td>
</tr>
<tr>
<td align="center" width="50%"><img src="media/song-line.jpg" alt="The line view"><br><b>line</b><br>Draw a tune with your finger. The line finds notes that fit the chord. Draw slowly for louder, wiggle for a tremble, jump for a slide, and choose whether it goes long, even, skipping or busy.</td>
<td align="center" width="50%"><img src="media/song-keep.jpg" alt="The keep view"><br><b>keep</b><br>Just play. When something was good, press <b>keep</b> and the last bars go round and round, with a ring on the disc for each player. <b>tidy</b> straightens the timing, <b>busy</b> sets how much is going on.</td>
</tr>
<tr>
<td align="center" width="50%"><img src="media/song-stage.jpg" alt="The stage view"><br><b>stage</b><br>The song as hills: how much each player does, from intro to end. Pull a hill up for more and down for less, or start from a shape: one drop, two drops, a slow climb, calm.</td>
<td align="center" width="50%"><img src="media/song-mix.jpg" alt="The mixer"><br><b>mix</b><br>A channel for every track, each with its level, left and right, tone, echo and room, and a light that shows how loud it is. <b>mute</b> one, or hear it alone with <b>solo</b>. Tap its name to choose another sound.</td>
</tr>
</table>

Notes can do more than sound: fade, slide, shake, repeat, come late, or play only sometimes. **surprise** writes something new that fits. Undo goes a long way back.

### The parrot's row

<p align="center"><img src="media/song-parrot.jpg" width="720" alt="A song with a fifth row at the bottom, where the parrot plays a tape in two places"></p>

In the browser there is a fifth row, for the tapes of [the parrot](#the-parrot). Tap a place to put a tape there, and pull to make it go on for longer. It stays in time with the band. Tap the parrot to let it rest.

### The shelf

<p align="center"><img src="media/song-shelf.jpg" width="720" alt="The song on the left and a shelf of blocks on the right, with a name under each"></p>

**shelf** holds blocks to mix and match: beats, bass lines, chords and melodies, and every block of the six songs. Choose a place in the song and tap one after the other while it goes round. Each takes the key and the chords of your song. Pull a block over from your song, or press **keep this one**, and it is under **mine** for later, in any song. **send** makes a small file of it for a friend.

### Keep it and share it

Tap the name of the song for the list. **keep it** puts your song there under its own name, and when you open another one, what you changed is kept first.

**share** sends it on:

- **send the song** makes a small file. A friend opens it in their drip, and the sounds you made yourself are inside. Nothing of theirs is replaced.
- **copy a link** puts the whole song in a link that opens in any browser. The parrot's tapes are too big for a link, so send the song for those.
- **save as sound** makes a WAV file to play anywhere, and **4 parts** makes one for each player, to go on with in another program.

## The parrot

<p align="center"><img src="media/parrot.jpg" width="720" alt="The parrot on the screen says hello, with its page below: how it listens and how it speaks"></p>

Choose **parrot** in the menu, in [the browser](https://jondot.github.io/dripsynth/). It repeats what it hears, and it keeps four things at once:

- **Say something** and it is on your keys right away, high and low. Hold the key, let it run to the end, or send it round and round. Play it backwards, or make the parrot tiny, giant or a robot.
- **Bring a song** from your computer, whole or in parts such as voice, drums and bass. The parrot finds the beat and the band follows. If it can't find it, tap along. Let it play the drums while you play the lead, or the other way round.

It listens with the band or right away, for as long as you talk or for one, two or four bars. What you record and bring stays in your browser until you send it to somebody, and it is there when you come back.

The desktop app and the plugins don't have the parrot yet.

## The advanced panel

Five pages, for when you want to go further.

<table>
<tr>
<td align="center" width="50%"><img src="media/operators.jpg" alt="The operators page"><br><b>operators</b><br>The whole FM voice: six operators, their envelopes and how they connect. <b>import</b> reads .syx files made for the DX7.</td>
<td align="center" width="50%"><img src="media/motion.jpg" alt="The motion page"><br><b>motion</b><br>Knobs that move by themselves. Three waves, two shapes, two macros and your playing, sent to any of 39 places.</td>
</tr>
<tr>
<td align="center" width="50%"><img src="media/effects.jpg" alt="The effects page"><br><b>effects</b><br>Drag the effects into any order. An eq, a compressor, and ducking that makes room for the beat. <b>quality</b> makes bright sounds cleaner and asks more of your computer.</td>
<td align="center" width="50%"><img src="media/playing.jpg" alt="The playing page"><br><b>playing</b><br>Pick a scale and every key fits. One finger can play a chord, spread out, strummed, or with a bass note.</td>
</tr>
</table>

The fifth page, **sounds**, is for keeping your own: save, name, search, and mark favourites, up to 256 of them. **export** and **import** share them as small `.drip` files.

Everywhere in the panel, **undo** goes back a step, and **a** and **b** hold two versions of a sound to compare.

## MIDI

<p align="center"><img src="media/settings.jpg" width="720" alt="The settings screen: the keyboard on the left, and what each knob does on the right"></p>

Plug in a keyboard and play. The desktop app hears it right away. In a browser, use Chrome or Edge, click the page once, and say yes when the browser asks. In a plugin, the host passes your keyboard on.

Press **keyboard + midi** in the menu to see what drip hears, and to choose the keyboard, channel, octave, touch, bend range and drum kit for the pads.

To give a knob another job, press a name on the right, then turn the knob. The small **x** forgets it, and **forget all** goes back to the start.

Keys, pitch bend, mod wheel, aftertouch, sustain pedal, volume and the usual knob numbers work with any keyboard. Pads on channel 10 play drums. Program changes pick sounds, and bank select picks the bank. The app can also follow a MIDI clock.

**Akai MPK mini.** drip knows the factory settings. The eight knobs are morph, cutoff, resonance, envelope, attack, release, echo and space.

- On the mk2, knob 1 and the joystick send the same number, so knob 1 is the mod wheel and knob 4 is morph.
- On the MPK mini IV, the knobs are known only for its DAW program. If they do nothing, teach them.
- A plugin can't see the name of your keyboard. Pick it once at **made for**.

**M-VAVE FM-1.** Its keys play drip. As it comes from the shop it sends only notes, so its knobs can't move anything. With the free CTL-1 or NOCT FM firmware they can, and drip knows their numbers.

Some hosts keep program changes and a few controllers to themselves.

## Play it from the computer's keys

<p align="center"><img src="media/computer-keys.jpg" width="720" alt="The computer page: a picture of the computer's keyboard with a note on each key, and a piano below"></p>

The row from `a` plays the white keys and the row above it the black ones. To change that, press **keyboard + midi** in the menu, then **computer**. Start from **piano**, **two rows**, **white keys** or **azerty**, or press any note and then the key you want for it. The drum pads and the buttons for octave, sound and play can move too. drip remembers it.

## A song in your music program

Put one drip on each track and give each its own sound. A start: a kit from **beats**, a bass from **neon**, strings from **poly 84**, an electric piano from **fm 83**, and a lead from **chip**.

Kits put their drums where most drum machines do: 36 kick, 38 snare, 39 clap, 42 closed hat, 46 open hat, 49 crash. Keys below 35 play the kick as a bass.

The pattern plays only when you press play on drip. Arpeggios, echoes and the pattern follow the tempo of your song.

## In your music program

- **Drums on their own tracks.** The plugin has 11 extra outputs, from kick to shaker. Turn on the ones you want. Those drums then leave the main output and skip drip's effects.
- **Ducking from another track.** Send a kick to drip's side input, then choose it on the **effects** page.
- **Automation.** Every setting has a plain name, in groups.
- **Your own sounds** are shared by every project on the computer.

On Linux, opening and saving files needs `zenity` or `kdialog`.

## Who lives in the screen

A drop in the synth, a whale in the mono synth and a bunny in the drum machine. In the groove box all of them play together, with an octopus on the chords. In the browser a parrot sits with them and repeats what you say. They sing when you play, nod to the beat, doze off when nothing happens, and do not like to be poked. Turn knobs while nothing plays, and they take out a phone and set something up too.

## Skins

Pick one in the menu. It changes how drip looks, never how it sounds, and both the app and your projects remember it.

- **plastic** is a white box with a few loud knobs. drip starts with this one.
- **fm 83** is dark brown with teal keys, red numbers and a green screen.
- **poly 84** is charcoal with red and blue strips, white sliders and bright buttons.
- **drip** is glossy, red and dripping.
- **walnut** has wooden sides, metal knobs, a long piano keyboard, and wheels for pitch and vibrato. They work with every sound.
- **anime** glows in a night sky. The four of them power up when the music does.
- **washi** is paper and light wood, with ink, a wave and a headband for everyone.
- **gold** is black with gold edges.
- **mod 94** is made of big pixels, in the grey and blue of a computer from back then.

## Build

```sh
./build.sh app       # out/drip.html, for a browser
./build.sh plugin    # out/drip.vst3 and out/clap for this computer, and out/drip.component on a Mac.
                     # The desktop app comes with them, in out/app
```

You need Blood 0.0.26. On Linux you also need a C compiler and the X11 headers, and on a Mac you need Xcode's command line tools.
`./build.sh windows` and `./build.sh mac` build the plugins and the app for those from Linux; the top of the script lists what they need.

Every push is built and tried on Windows, Mac and Linux by `.github/workflows/build.yml`. To make a release, set the number in `VERSION`, write what changed in `CHANGELOG.md`, then press **Run workflow** under Actions with **release** ticked, or push a tag such as `v1.0.0`.

## Where things are

| Folder | What it holds |
|---|---|
| `core/` | The whole synthesizer in Blood: sound, sequencer, and every pixel of the panel. `blood test` runs its tests. |
| `media/` | The pictures and clips on this page. |
| `web/` | The page around the WebAssembly build. |
| `plugin/` | The C layer that hosts call: `drip.c` is the VST3 plugin, `clap.c` and `au.c` translate for the other two, and there is one small window file per system. `app.c` is the desktop app, with one `app_` file per system. |

## License

drip is under the [MIT license](LICENSE). The parts that came from others keep their own:

`plugin/vst3_c_api.h` is from version 3.8.1 of Steinberg's [VST3 C API](https://github.com/steinbergmedia/vst3_c_api), under the license in `plugin/vst3_c_api.LICENSE.txt`. VST is a trademark of Steinberg Media Technologies GmbH. `plugin/clap/` holds the headers of [CLAP](https://github.com/free-audio/clap) 1.2.6, under the license in that folder.

The fm voices come from Dexed's engine, under the Apache License 2.0. See `NOTICE` and `licenses/`. DX7 is a trademark of Yamaha. drip is not connected to Yamaha, Roland, Korg, Moog Music, Akai or M-VAVE.
