/*
 * MidiSyncTool - what each row and figure means, for its tooltips. Included by msDraw.c only.
 *
 * Copyright (C) 2026 Chris Turner <chris_purusha@icloud.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef MS_HELP_H
#define MS_HELP_H

#include "controlHelp.h"

// *INDENT-OFF*
static const tSynthLibHelp kMsHelp[] = {
    {"MASTER", "Host tempo", "The tempo the host gives, which the clock sent out follows."},
    {"MASTER", "Transport", "Whether the host is playing. The clock starts and stops with it."},
    {"MASTER", "Position (beats)", "Where the song is, in beats from its start. The clocks are placed on this."},
    {"SETUP", "MIDI out port", "Where the clock goes: the port of the machine to keep in time. It stays at none until you choose, so that nothing is driven by surprise."},
    {"SETUP", "Analyse audio", "The side of this track that carries the machine's sound. It is listened to for hits, which are timed against the clock."},
    {"SETUP", "Compensation", "How much earlier the clock is sent, to make up for the machine answering late. The outer arrows move it by 1 ms, the inner ones by 0.1 ms."},
    {"SETUP", "Mode", "Generate + measure is for setting up. Generate clock only is for every day: nothing is listened for. Monitor sends no clock, and only judges how steady a beat is."},
    {"SETUP", "Clock in", "A port bringing in another machine's clock, to be measured. It is never followed, so nothing here changes because of it."},
    {"SETUP", "Fitted grid", "The beat found in the sound. Hits are judged by how far they fall from it."},
    {"SETUP", "Clocks sent", "MIDI clocks sent so far, 24 to a beat. It climbs while the host plays and a port is chosen."},
    {"SETUP", "Commit margin", "How long before it is due each clock is handed to the system, which then sends it exactly on time. About 10 ms is right, with the worst well above 0. Under 0, clocks go out late."},
    {"SETUP", "Late clocks", "Clocks that were handed over after they were due, so that they went out late. It should stay at 0. If it climbs, a larger host buffer or less load helps."},
    {"SETUP", "Host block jitter", "How unevenly the host asks for its audio. This is the host's own, and is filtered out before the clock is timed: a large figure does no harm while the one below it stays small."},
    {"SETUP", "*host split blocks", "Times the host asked for one buffer in two parts. It is put right, and is no fault."},
    {"SETUP", "*after filtering", "The unevenness left once the host's own has been taken out, and so the most the clock can inherit. It should be far smaller than the figure above. A resync is a fresh start, after a stop or a jump."},
    {"CLOCK INPUT", "Incoming", "The tempo of the clock coming in, and the time between its clocks, measured over many of them."},
    {"CLOCK INPUT", "Jitter", "How far the incoming clocks fall from an even spacing. Under 1 ms is a good clock; several is a loose one."},
    {"CLOCK INPUT", "vs host", "How much faster or slower it runs than the host, in parts per million. Two machines set to one tempo agree to about 20; thousands means that the tempos really differ."},
    {"CLOCK INPUT", "Transport", "Whether the other machine is running, and how many clocks have arrived."},
    {"CLOCK INPUT", "Dropouts", "Times the clock stopped or skipped and the measuring began again. 0 is right; if it climbs, look at the cable or the sender."},
    {"MEASURED DEVICE*", "Round trip", "From a clock being due to its sound arriving back here, averaged. It takes in the machine, the interface and the host's buffer. What matters is that it is steady: a fixed delay can be made up for."},
    {"MEASURED DEVICE*", "Jitter RMS", "How much the hits wander around their average. Under 0.25 ms is excellent, under 0.75 good, and over 2 is heard as sloppy. No compensation can remove it."},
    {"MEASURED DEVICE*", "Peak deviation", "The furthest any one hit has fallen from the average. One far above the jitter is a single stray hit."},
    {"MEASURED DEVICE*", "Min / max", "The quickest and the slowest answer so far. The closer together, the steadier the machine."},
    {"MEASURED DEVICE*", "Window", "How many hits the figures rest on. More is surer."},
    {"MEASURED DEVICE*", "Detections", "Hits heard when due, due but not heard, and heard when none was due. Missed or spurious ones mean the sound is too quiet, too busy or not on every beat: use a short, dry hit."},
    {"MEASURED DEVICE*", "Clock drift", "How far the audio interface's clock runs from the computer's own, in parts per million. Tens are normal and harmless, as the clock follows along. It takes half a minute to measure."},
    {"LATENCY BREAKDOWN*", "Schedule lead", "How far ahead the clock is prepared, so that none is late. It is this plug-in's own, and Compensation makes up for it."},
    {"LATENCY BREAKDOWN*", "Host buffer", "The part of the round trip that is the host's buffer. It delays what is heard here, not the machine itself."},
    {"LATENCY BREAKDOWN*", "Interface A/D", "The part of the round trip that is the interface turning the sound into numbers, as its driver reports it."},
    {"LATENCY BREAKDOWN*", "Device MIDI to audio", "What is left: how long the machine takes from a clock to its sound. This is what Compensation should be set to."},
    {"LATENCY BREAKDOWN*", "Device + interface", "What is left: the machine, and the interface too, as its driver does not say how much is its own."},
    {"LATENCY BREAKDOWN*", "Musical delay", "How late the machine would sound with no compensation: the lead and the machine's own delay together."},
    {"LATENCY BREAKDOWN*", "Compensation", "What is set now, and how far ahead the clock goes out in all, with the lead added."},
    {"LATENCY BREAKDOWN*", "Residual", "The machine's delay less the compensation. 0 is done; above it the machine is still late by that much, below it early."},
    {"QUALITY", "TIMING QUALITY", "A verdict on the jitter: EXCELLENT under 0.25 ms, GOOD under 0.75, FAIR under 2, and POOR above. It needs at least four hits."},
    {"QUALITY", "Deviation", "Each bar is a hit: above the line it came later than the average, below it earlier. Even and short is good; a slope means the delay is changing. The scale follows the furthest hit."},
    {"BUTTON", "Clear these figures", "Starts the margins, late clocks, jitter, tempo and graph again from nothing. The clock runs on, and the measured device is kept."},
    {"BUTTON", "Use measured", "Sets Compensation to the measured delay of the machine, in one step. It needs a measurement first."},
};
// *INDENT-ON*

#endif // MS_HELP_H
