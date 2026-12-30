# MidiSyncTool

[![MidiSyncTool: MIDI clock, sent and measured. For Mac and Linux](Docs/MidiSyncTool-promo.png)](https://github.com/chrispurusha/MidiSyncTool)

Sends MIDI clock to your hardware, and measures what the hardware does with it. An effect plug-in for a DAW.
A VST3 and an Audio Unit for Mac, and a VST3 for Linux (experimental).

**The easiest way to install it is with [ChrisPurushaInstaller](https://github.com/chrispurusha/ChrisPurushaInstaller)**, which also keeps it up to date and can remove it.
Or download it from the [releases page](https://github.com/chrispurusha/MidiSyncTool/releases) and follow the "Read Me First.txt" inside:

| | |
|---|---|
| Mac | `.dmg`: macOS 12 or later, Apple silicon or Intel. VST3 and Audio Unit |
| Linux | `-linux.tar.gz`: glibc 2.31 or later (Ubuntu 20.04, Debian 11), X11 or XWayland. Intel and ARM. VST3 |

It is free and open source. Donations are gratefully received: see [Support](#support).

## What it does

MIDI clock out of a DAW is usually jittery, and the jitter is not the same as the hardware's own latency: the two get blamed for each other. This tells them apart.

- Takes the **host's** musical timing as the reference, corrects for the host's own block jitter, and schedules a clean clock to the MIDI output you choose.
- Listens to the audio coming back, and measures the hardware's latency, jitter and drift.
- **Compensation** sends the clock early by what it measured.
- Times an incoming MIDI clock too: somebody else's master, or its own output looped back. It only measures it, and never steers its own clock from it.

What it has shown so far is in [Docs/measurements.md](Docs/measurements.md), with four clock masters compared. In short, on that rig the drum machine's own timing swamps every
difference between the sources, and what separates the masters is **tempo accuracy**, not jitter.

## Using it

1. Put it on the audio track the hardware comes back on, and choose its **MIDI out port**. It starts at "none", and sends nothing until you do.
2. Leave **Mode** at Generate + measure, have the hardware play one short sound on every beat, and start the transport.
3. When the figures settle, press **Use measured**.
4. Change the mode to Generate clock only.

| Mode | |
|---|---|
| **Generate + measure** | Sends the clock and listens to what comes back. The one to set up in |
| **Generate clock only** | Sends the clock and measures nothing. The everyday setting, on any track. Left measuring where the hardware does not come back, it counts a miss on every beat |
| **Monitor** | Sends nothing, and finds the beat in the audio instead, to measure gear running on another clock |

## State of it

A beta.

| | |
|---|---|
| Mac | Working, and taking real measurements |
| Linux | Opens in REAPER on ARM, with its clock timed by a loopback. Not yet tried with a real instrument, and the Intel and AMD version has not been run yet |

A report helps, that something works as much as that it does not: please [open an issue](https://github.com/chrispurusha/MidiSyncTool/issues/new) with your system, your DAW and the hardware.

More: the [concept](Docs/Concept.md), the [design](Docs/design.md), and [every measurement and trap](Docs/findings.md).

## Building

See [Docs/build.md](Docs/build.md). It is built on a Mac, with [SynthLib](https://github.com/chrispurusha/SynthLib) checked out beside this folder, and the VST3 SDK for the VST3.

## Support

If this is useful to you, you can [buy me a coffee](https://www.buymeacoffee.com/chrispurusha).

## Licence

GPL v3 or later: [LICENSE](LICENSE). Others' work it uses: [THIRD_PARTY.md](THIRD_PARTY.md).

## Trademarks

VST is a trademark of Steinberg Media Technologies GmbH. Other names here are trademarks of their owners, who have nothing to do with this project.

## Working with LLMs

Development started as a solo project. As the project has evolved, I've recently incorporated LLM-assisted development into the workflow, using it as a tool for research, coding, debugging, and experimentation.
