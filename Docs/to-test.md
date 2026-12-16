MidiSyncTool TO TEST

Finished code that is built but not yet checked against a real host.
Confirmed -> delete the line. Check failed -> move it to todo.md.

- ***COMPENSATION AT ZERO, SOURCE OFF THE AUDIO THREAD, QUIETER JUMP LOG (2026-12-16)*** - msClock notes §7: with Latency compensation at 0 the clock is no longer one lookahead (10 ms) late, and turning the dial back to 0 mid-run takes the old advance out at once. msMidi notes §10: picking a Clock source connects on a worker, not in process(). msPlugin notes §11: a tempo ramp logs no JUMP lines (mstDriver --ramp: 0, against 20 before). TO CHECK in Live: a drum machine on the clock lands on the grid at compensation 0; choosing a clock source mid-playback causes no dropout.
- ***THE PANEL VIEW IS SYNTHLIB'S (2026-09-11)*** - msView.m is gone; the editor is SynthLib/plugin/synthlibPanelView.m drawing msDraw.c, shared with GenBridge, with MidiSyncTool's own class name (MidiSyncToolPanelView). Checked offline: pixel-identical before and after in tools/vst3host, auval passes, and clicks land - three presses on > took compensation from 0.0 to 0.3 ms, and the Mode drop-down opens. STILL TO CHECK in Live: a live resize, and GenBridge and MidiSyncTool editors open in one set at once - each must draw and respond as itself.
- ***VST3 AND AUDIO UNIT, ON SYNTHLIB'S SHARED WRAPPERS (2026-09-11)*** - msVst3.cpp and msEditor.mm
  are gone; plugin/msPlugin.c carries the processor's logic across unchanged and describes the plug-in
  to SynthLib/plugin/, and ./do-plugin builds MidiSyncTool.vst3 and MidiSyncTool.component (aufx MSyn
  CPur). Checked offline: auval clean; both editors open (GenBridge's tools/vst3host, G2-Edit's
  tools/auhost); tools/mstDriver --realtime through IAC, three runs each against the pre-port build:
  333 ticks every time, interval RMS 0.020-0.023 ms new against 0.019-0.022 ms old, and the plug-in's
  own log shows identical loop-wrap handling. STILL TO CHECK in Live: (1) an existing set reopens with
  its port, mode, compensation and clock source - the class ids are unchanged and the saved bytes
  identical; (2) a saved port whose INDEX has moved is now also corrected in Live's own panel; (3)
  loop wraps still give exactly one tick each on a 512-frame buffer, where Live splits the block;
  (4) Clear still clears; (5) the editor size is remembered per set, which it never was. In Logic:
  whether the clock runs at all - an Audio Unit's transport comes from HostCallbacks, which answer for
  the host's position rather than the block being rendered, so its jitter needs measuring before it is
  believed.

- THE CONFIRMED BUFFER SETTER (2026-09-09), which changes what a measurement run means: run
  mstDriver with --block at a size the device is NOT already at, and confirm the line it prints
  names the size you asked for rather than the previous one. Before this the set was fire and
  forget and the read-back could return the old size. Worth re-reading any measurement whose
  block size looks wrong for its numbers.
- THE "CLEAR THESE FIGURES" BUTTON (2026-09-03), on the Clocks sent / Fitted grid row. Let a run
  build up a worst case, press it, and check that commit margin, late clocks, block jitter AND its
  worst case, the drift window, the measured BPM and the trace all go back to nothing together -
  and that the MEASURED DEVICE figures below do NOT. The log should carry one "figures cleared from
  the panel" line per press.
- THAT THE CLEAR DOES NOT DISTURB THE CLOCK, which is the thing that would make it worse than
  useless: press it mid-run with hardware listening and confirm no audible step, 0 late clocks
  across the press, and that the commit margin comes straight back to where it was rather than
  climbing from zero. ms_clock_reset_stats() is written to touch the model's FIGURES and not the
  model, and this is the check that says so.
- THE SHORTER WINDOW (2026-09-03), MS_CANVAS_H 890 -> 830. Measured with a stubbed renderer to end
  at 816 with a 14-unit margin in all seven arrangements, but that is the LOGICAL canvas: check in
  Live that the window itself came out proportionally shorter, that the trace did not lose its
  height, and that nothing is clipped at the bottom in the tallest arrangement - Generate + measure,
  running, with a clock source chosen and both the dropout and split rows showing.

- THE WINDOWED HOST BLOCK JITTER (2026-09-03). The "Host block jitter" row now reads
  "0.212 ms RMS over 9.9 s  (worst ever +5.209)". Watch the span climb to 10.0 s and stay there,
  and check it reads shorter at a small buffer - at 32 frames the ring saturates and it should
  settle near 2.7 s rather than pretend to ten. Then provoke a hiccup (bring another application to
  the front briefly, or load a heavy device) and confirm the RMS RECOVERS within ten seconds
  instead of crawling, while "worst ever" keeps the number.
- THAT THE WORST CASE IS STILL THE SPLIT-BLOCK DETECTOR, same row: the checks below on the
  split-block fix read the WORST, which is deliberately unchanged and still all-time. If the worst
  now moves with the window, the labelling is wrong and those checks are measuring the wrong thing.
- THE LOG'S TWO FIGURES (2026-09-03): the "timing |" line now carries both
  "block period RMS <all-time> / <recent> over <span> s", and the "model |" line still divides the
  residual by the ALL-TIME one. Confirm in a real session that the model line's percentage did not
  change character - if it did, the wrong denominator went in.

- THE "USE MEASURED" BUTTON (2026-09-03), on the Compensation row of the LATENCY BREAKDOWN. Measure
  a device in Generate + measure, switch to Clock only so the figures go HELD, and press it: the
  Compensation row should take the DEVICE term - the breakdown's last bar - and the Residual row
  should drop to +0.00. Live's own generic parameter panel should show the same value, since the
  button goes through the parameter rather than round the host's back. It must stay clickable while
  the figures are held; that is the workflow it exists for.
- THAT THE BUTTON'S VALUE IS THE RIGHT ONE, which no click can prove: it is the round trip MINUS the
  host buffer, and it still contains the interface's A/D because inputPathMs is zero until an audio
  loopback measures it. So it over-compensates by the converter, sub-millisecond to a couple of ms.
  The end-to-end check is still the one findings 2026-09-02 asks for - the host's own audio as a
  reference, QU-24 out 29 patched back to an input.
- THE ROWS AROUND IT, which changed meaning: "Total musical delay" (lead + round trip) is now
  "Musical delay" (lead + device) and Residual is now device - compensation rather than
  total - compensation. Check by eye that the compensation row's value does not run under the
  button at x 372, at a compensation of 100.0 ms which is the longest it gets.

- THE SPLIT-BLOCK FIX AT A LOOP BOUNDARY (2026-09-03), and the reading that settles it. Set a 512
  frame buffer, loop a bar, play for a few minutes and watch "Host block jitter". THE NUMBER TO
  READ IS THE WORST CASE BESIDE THE RMS, not the RMS: before the fix it walked up towards a whole
  buffer (measured -10.412 ms against a 10.667 ms cycle) and jumped every time round the loop;
  it should now stay at whatever the host's real worst block is, around a millisecond, and NOT
  step at the wrap. A "host split blocks" row should appear under it with a non-zero count - if it
  stays absent the correction is not firing and the run proves nothing.
- THE LATENCY BARS ACROSS A LOOP, same run: the breakdown's Host buffer bar should now hold still
  at the wrap. It was being told the buffer was 8 frames on the two calls a split produces.
- THE SAME AT 256 FRAMES, which is the control: Live does not split there, so the split count must
  stay at zero and every figure must read as it did before this change.
- THE PANEL'S NEW SHAPE (2026-09-03). The canvas went 920 -> 890 and the graph now follows the
  content instead of being anchored to the canvas bottom, so the gap CT reported between the
  latency breakdown and the trace should be gone. Check all three modes and both a chosen and an
  unchosen clock source: the trace should sit just under the breakdown in every one of them, with
  any leftover room at the BOTTOM EDGE, and it must never overlap the Residual row.

- THE CLOCK INPUT IN LIVE (2026-09-03). Pick a source on the new "Clock in" row and confirm the
  CLOCK INPUT section fills: BPM, ms/clock, jitter, "vs host" in ppm, and RUNNING following the
  master's transport. Verified offline against synthetic clocks and against our own output through
  IAC; never against a real external master.
- THE MEASUREMENT THE CLOCK INPUT EXISTS FOR: point Live's Sync at IAC Bus 1, point Clock in at the
  same port, and read Live's own clock jitter. Then set the plug-in's output to IAC instead, with
  Live's own sync OFF, and read ours the same way. Same code, same reference, both figures - this is
  the A/B the project has never been able to make honestly.
- Whether the "vs host" ppm figure is steady in a real host. Offline it wanders +/-26 ppm run to run
  against a fit standard error of about 3 ppm, which is suspected to be the usleep harness's pacing
  rather than the estimator. If Live shows the same wander, the estimator is at fault and the window
  or the gap ratio wants revisiting.
- MONITOR MODE AND THE CLOCK INPUT AT ONCE, which is now possible and has never been run: the audio
  grid and the MIDI clock fitted simultaneously from two independent references. They should agree.
- The SETUP heading and the fifth control row, by eye. The canvas grew from 770 to 920 units for the
  CLOCK INPUT section; check nothing collides with the graph, which is anchored to the bottom, and
  that the taller panel is not awkward in Live's plug-in window.
- The clock source surviving a saved set, including the case the destination side already handles:
  save with a source chosen, unplug or switch off that port, reopen, and confirm it says so rather
  than silently listening to a different one. The name is stored, not the index.
- THE BACKGROUNDING FIX (2026-09-03). Reproduce what caused it: play in Live, watch Host block
  jitter settle, then bring another application to the front for half a minute and come back. The
  figure must stay where it was, and if the stall was long enough the row should read "(1 gap
  ignored)". Before this fix that scenario reported tens of milliseconds and never recovered.
- Whether Live announces the suspension at all - watch for setProcessing(0)/setActive(0) in
  /tmp/midisynctool.log around a backgrounding. If it does, ms_stats_gap() handles it and the gap
  count stays 0; if it does not, the 250 ms guard catches it and the count goes up. Either is
  correct, but which one fires says what Live actually does and is worth knowing.
- THE THREE-WAY MODE DROP-DOWN IN LIVE (2026-09-03), which replaced the two-state toggle on the
  same parameter id. Check the menu opens on the row and lists all three; that choosing one changes
  the box colour (neutral / blue / amber); and that Live's own generic parameter panel shows it as
  a three-step list reading "generate + measure", "clock only", "monitor".
- SAVED-STATE COMPATIBILITY, which is the claim that costs the most if it is wrong: open a set
  SAVED BY THE PREVIOUS BUILD with the Monitor toggle ON, and confirm it comes back in Monitor and
  not in Clock only. Then save in each of the three modes and reopen.
- THE HELD RENDERING, which is geometry and colour and can only be judged by eye. Measure something
  so there are real figures, then switch to Clock only: the MEASURED DEVICE heading should gain
  "- HELD FROM THE LAST RUN" with a line under it, every figure below should drop a tier, the
  latency breakdown's bars should drain to drab, the verdict should lose its green and read
  "(held)", and the graph trace should go dark. Check the extra held line does not push the
  breakdown into the graph, which is anchored to the canvas bottom and will not move for it.
- MONITOR MODE'S NEWLY DIMMED ROWS: Commit margin, Late clocks and "after filtering" should now
  read a dash rather than a perfect 0.000, and LATENCY BREAKDOWN should say NOT APPLICABLE with no
  full-width Schedule lead bar. This was a real misreading, not a cosmetic change.
- THAT THE CLOCK IS UNTOUCHED IN CLOCK-ONLY MODE over a long run in Live - commit margin, late
  count and the model residual should look exactly as they do in Generate + measure. Verified
  offline (313 ticks, 0 late, +12.7 ms mean margin) but not in a host.
- The port row dimmed in monitor and the analyse row dimmed in clock-only: both must still be
  CLICKABLE and settable while dim, so a rig can be set up before switching modes.
- LOOP WRAP, which is the open question. The first capture had a 2-second heartbeat, far too coarse
  to show what Live does at a loop boundary. The build now logs "JUMP" the moment projectTimeMusic
  departs from where a steady tempo says it should be, so a wrap is caught exactly. Set a short
  loop, let it go round several times, and read the JUMP lines - what matters is whether ppq goes
  BACKWARDS cleanly to the loop start, whether the sample position does the same, and whether the
  first block after the wrap is a normal-sized one.
- TEMPO CHANGE - not exercised in the first capture (CT: "I forgot to change the clock bpm"), so
  tempo stayed at 105 the whole time. Change it while playing and watch for a tempo-change line and
  for whether ppq stays continuous across the change or steps.
- Audio passthrough: the plug-in copies input to output. Confirm a track with it inserted still
  passes audio unchanged, including when the host hands the same buffer for in and out.
- Clock delivery jitter in LIVE. Settled offline against a real device callback: 0.033 ms RMS, and
  the 0.92 ms was the usleep harness (findings 2026-09-02). What is still unknown is Live itself,
  whose block timing is its own. Point the plug-in at IAC in Live (MST_MIDI_DEST) and read the
  "timing |" lines in /tmp/midisynctool.log.
- Whether MS_LOOKAHEAD_MS earns its place. The commit-margin telemetry now answers it from inside a
  host: if "late" stays 0 and the minimum margin never falls far below 10 ms, the lookahead is doing
  nothing and can go. Offline against the QU-24 the minimum was +10.04 ms with 0 late out of 332.
- Transport in LIVE. Start/SPP/Continue/Stop are verified against the harness only. What matters in
  Live is whether starting from a non-zero position produces SPP before Continue, and whether the
  Tempest lands on the right beat as a result.
- The 21.94 ms note round trip against a second reference. It is repeatable and the detector is
  clean, but nothing yet confirms the absolute figure - only that it is consistent. An audio
  loopback (QU-24 out 29 back to in 15) would pin the constant part of it.
- THE PANEL'S CONTROLS IN LIVE: the port drop-down, the analyse-channel drop-down and the
  compensation stepper. Verified offline through --param only; the click path itself has not run in
  a host. Check too that a saved set reopens on the right port, and that it says "waiting for" when
  that port is switched off.
- The "blocks |" line's change count was printing TICKS, not blocks. Fixed after the run that found
  Live's 8..256 range; the range and the change count were right, the denominator was not. Re-read it.
- Whether Live's 8-frame minimum block ever coincides with a tick. Nothing has gone wrong, but a
  block that short is 0.167 ms and the tick placement arithmetic inside it has never been examined.
- Whether the resync threshold of 30 ms is right in Live: a tempo change or a loop should re-anchor
  cleanly, and the resync count on the panel says whether it is doing so more often than it should.
- TEMPO AUTOMATION IN LIVE. The rate term used to be dead under a ramp and now runs; mstDriver --ramp
  covers it offline but Live's own ramp reporting has never been seen. Watch the resync count and the
  drift figure across an automated tempo move.
- The new "model |" log line - raw, residual, per cent, worst block, resyncs, blocks - in a real host.
  It is the line that answers the residual question without needing the panel open.
- Drift in LIVE. Offline against the QU-24 it settles at -19 ppm within a couple of ppm; Live's own
  block timing is its own, and the figure should be checked to be as steady there.
- THE PANEL IN LIVE. It builds, the controller connects, the slot crosses and createView returns a
  view - all verified in the harness, none of it in a real host. Insert on a track, open the editor,
  and check that the figures move and that resizing behaves.
- Latency compensation against real hardware. Proved only against the harness's synthetic device so
  far; MST_OFFSET_MS=-21.9 should bring the Tempest onto the beat and has not been tried.
- MONITOR MODE against a genuinely free-running master. Validated only against digitally injected
  clicks so far (461.548 ms recovered against a true 461.5385, jitter 0.017 ms). What has NOT been
  tried is a real external master: start the Cirklon's own transport so it does not depend on Live,
  then switch the panel to Monitor and confirm the fitted BPM matches the Cirklon and the jitter is
  in the same region as the 0.113 ms measured while we were clocking it.
- Monitor mode with a pattern containing RESTS, which is what the grid-slot assignment exists for.
  Every test so far has had a hit in every slot, so the empty-slot path is unexercised.
- The Mode control itself in Live: that it survives a saved set, and that leaving monitor mode
  mid-playback re-sends START or SPP + CONTINUE rather than resuming silently. Now also from
  Clock only, which never stopped the clock and so must NOT re-send anything on the way out.
- THE THREE PANEL LAYOUT FIXES (2026-09-03), which are geometry and can only be judged by eye in a
  host. The compensation row now has its own 132 px value box instead of the shared 330, so its
  arrows sit together rather than a third of a panel apart; every button is inset by
  DRAW_BUTTON_MARGIN so it stops drawing 4 px past its row into the row below; and the Mode row
  draws its own TEXT_H label instead of going through draw_button(), which sized the text off the
  row height and ran the sentence off the end of the box. Check the four rows line up, that the
  arrows still hit where they are drawn, and that the mode sentence fits.
- COMPENSATION NOW STEPS AT TWO SIZES (2026-09-07): the row has four arrows, [<<][<] value [>][>>],
  1.0 ms on the outer pair and 0.1 ms on the inner, and the result is snapped to a tenth so a
  measured figure like 11.8 ms can be trimmed to 12.0 rather than only ever to 12.8. The value box
  widened from 132 to 186 px to hold them. Check by eye that the four arrows fit, that the reading
  is not crowded, that the right-hand pair does not read as belonging to the Mode row below, and
  that each arrow moves the figure by the amount it should in BOTH directions.
- SETUP ROW CAPTIONS renamed (2026-09-07): "Port" is now "MIDI out port" and "Analyse" is now
  "Analyse audio". Check the longer captions still fit the 150 px column before the value boxes.
- COMPENSATION: the end-to-end result is CONFIRMED (recordings align, with Live's Keep Latency on)
  and is written up in findings.md. What is NOT yet checked is the behaviour at the extremes -
  that raising the figure past a tick period (20.8 ms at 120 BPM) no longer snaps back, and that a
  tempo change mid-run does not disturb the grid.
- The catch-up burst at the head of a run, which the fix above makes real: the first one or two
  ticks now go out together at the transport start because they cannot be sent earlier. Check that a
  run still STARTS cleanly - the opening beat is expected to be late, but nothing after it should be
  - and that the worst-case jitter figure is not polluted (those ticks are excluded from the stats).

- THE MIDI LISTS RE-READING THEMSELVES (2026-09-08). The mechanism is verified offline against
  virtual endpoints by tools/midiListTest.c; what follows is the same thing through a real host and
  real hardware, which nothing below has been. With the plug-in loaded and a session running, switch
  on a synth or plug in an interface, then open the MIDI out port menu: the new port must be in the
  list. Before this it never appeared for the life of the session. Check the Clock in menu the same
  way, and check the reverse - switch something OFF and confirm it leaves the list on the next menu
  open rather than staying as a dead entry.
- THAT THE RE-READ COSTS THE CLOCK NOTHING, which is the point of the shadow rebuild: run a clock to
  hardware, provoke a setup change, open the menu, and confirm no late clocks and no audible stumble
  at the moment the list is rebuilt. Then the case it was actually written for - a SECOND
  MidiSyncTool loaded into the same set, clocking a different port, must not miss a tick while the
  first one's menu is opened.
- THAT LISTENING SURVIVES A REBUILD: pick a clock source, switch some OTHER MIDI device on or off so
  the source list is rebuilt and the indices move, and confirm the CLOCK INPUT section keeps
  reading - and that saving the set then writes the right source name. Then switch off the source
  itself and confirm the log says it has gone away and the panel stops claiming to listen.
- THE HAZARD THE REBUILD INTRODUCES, worth provoking deliberately while it is on the todo: with a
  clock running to a chosen port, unplug a device that sits EARLIER in the destination list and
  open the menu. The selection is an index, so the clock may now be driving the device that moved
  into that slot. Confirm whether it does - that is the measurement the "selection should follow the
  name" todo needs.
