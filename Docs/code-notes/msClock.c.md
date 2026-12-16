# msClock.c notes

The longer comments from `msClock.c`, moved here 2026-09-12 so the code reads cleanly. The code points at each as `// notes §k`. Verbatim and in file order; each is titled by what it documents.

## 1. `MS_CLOCKS_PER_BEAT`

A MIDI beat is a SIXTEENTH note, not a quarter and not a bar - six MIDI clocks. Song Position
Pointer counts those, 14 bits, LSB first. It is the only way to tell a device where "continue"
means, and a device that receives Continue without one resumes from wherever it last was, which
is rarely where the DAW is.

## 2. `ms_clock_process()`

WHERE THE HOST SAYS WE ARE IS NOT ALWAYS WHERE WE ARE, and that is the whole difficulty.

Live reports musical position at the start of each block, and it never splits a block at a loop
boundary - so a wrap always falls INSIDE a block. Worse, the block after a wrap reads EXACTLY the
loop start whatever the true position, and the true sub-block phase only turns up in the block
after that. Measured at 130 BPM: 3.998222, then 0.000000, then 0.009750 - where a continuous
reading would have given 4.009778 and 4.021334.

So a generator that trusts the reported position across a wrap places every following tick up to
a block early - 5.3 ms at 130 BPM, and systematic rather than random, which is exactly the defect
this tool exists to find in other people's equipment.

The handling: detect that the position went backwards while cycling, work out from the PREVIOUS
block where the wrap really fell, and carry on counting ticks from there rather than from what
the host claims.

## 3. in `ms_clock_process()`

NO DESTINATION MEANS NOT RUNNING, and that is separate from the "nothing sensible to work
with" case below. Monitor mode reaches here every block, and leaving `running` set through it
would mean the transport edge was missed: on leaving monitor mode mid-play, restarted would be
false and no START or SPP would ever be sent, so the device would sit there taking clock with
no idea where in the bar it was.

## 4. in `ms_clock_process()`

THE MODELLED BASE IS DROPPED, not merely left behind. The residual below is the step from
one block's base to the next, and the model does not run while stopped - so keeping it
would make the first block of the next run measure the whole stopped GAP as a single
residual sample. Seconds of it, squared, into a sum that never forgets.

## 5. in `ms_clock_process()`

START OR CONTINUE, on the edge into playing. The distinction is not cosmetic: Start means "from
the beginning" and a device that receives it jumps to bar 1 whatever the DAW's playhead says.
Anywhere else has to be Continue, and Continue is meaningless without a Song Position Pointer
first to say where.

## 6. in `ms_clock_process()`

A TICK ON THE DOWNBEAT ITSELF, at the same instant as the Start, rather than one twenty-fourth
of a beat afterwards.

With phase left at zero the first tick falls a whole tick after the transport message - 19.2 ms
at 130 BPM. That is defensible by the standard, and it is also an ambiguity the latency
measurement cannot afford: gear differs on whether step 1 fires on the Start byte or on the
first clock after it, and the two readings would differ by exactly that 19.2 ms with nothing
to say which was right. Placing the first tick ON the start moment collapses the two answers
into one.

## 7. in `ms_clock_process()`

THE COMPENSATION, folded into the phase - see the long note in msClock.h for why it cannot be
a subtraction from the timestamp.

Tracked incrementally rather than reapplied, because the advance is a fixed number of
MILLISECONDS and therefore a changing number of quarter notes: a tempo change has to move the
phase by the difference, and reapplying the whole thing every block would move it by the whole
thing every block.

APPLIED AT EVERY SETTING, ZERO INCLUDED (2026-12-16). It used to be skipped while the
compensation was 0, which left out the lookahead L as well: with the dial at zero the whole
clock ran L late, and turning the dial back to zero mid-run left the last advance standing,
because nothing applied the difference. The advance is L + D, and D = 0 still leaves L.

## 8. in `ms_clock_process()`

NOT WRAPPED INTO ONE TICK, and the wrap that used to be here is worth describing because
it looked obviously safe and silently destroyed the feature.

The reasoning was "a periodic stream shifted by a whole number of tick periods is the same
stream", so only the remainder need be applied. That is true of an anonymous pulse train
and FALSE HERE, because the receiver COUNTS these pulses from the Start it was given. Tick
n means musical position n/24 of this run. Dropping a whole tick period of advance does not
shift the grid onto an equivalent one - it hands the device one fewer tick, so the device
sits one tick behind where the compensation was asking it to be, and the advance actually
delivered is ((D + L) mod P) - P: NEGATIVE at every setting, and non-monotonic in the dial.
Simulated at 120 BPM, P = 20.833 ms: 11.8 ms asked gave 19.9 ms LATE, 21.9 ms asked gave
9.8 ms late. The panel appeared to do nothing useful, which is exactly how it was reported.

So the whole advance goes into the phase, and the emission loop below realises the
whole-tick part by sending the catch-up ticks. That is not a workaround, it is what the
compensation MEANS: to have the device D + L ahead, it must have been given the ticks for
the next D + L of music. The cost is the burst at the head of a run, which is the casualty
the note in msClock.h already names - those ticks cannot be sent before the transport
started, so they go out together as soon as it does and the opening beat stays late.

## 9. in `ms_clock_process()`

---- the timebase model -------------------------------------------------------------------

See the long note in msClock.h. The observation is this block's wall time; the prediction is
where the model says musical position runQn falls; the ticks below are stamped from the model.

## 10. in `ms_clock_process()`

A TEMPO CHANGE RE-SLOPES THE LINE, it does not perturb it. Leaving the old slope in place and
letting the PI correction discover the new one puts a large error into the filter for as long
as it takes to converge - and forces Kp to stay high enough to converge quickly, which is
exactly what costs jitter. Handling tempo explicitly is what lets Kp be small.

The line is re-sloped through the CURRENT predicted point rather than through the observation,
so phase is continuous across the change and only the gradient after it differs.

ANCHORQN IS DELIBERATELY LEFT WHERE IT IS, which is not how this first read. Moving it to runQn
is the obvious way to re-slope, and it silently disables the rate term: that term estimates the
slope error as errorNs/span with span measured from the anchor, and it is gated on span > 1.0
quarter note. Re-anchoring set span back to one block - about 0.012 QN - so a tempo change
stalled rate learning for half a second, and under tempo AUTOMATION, which reports a change on
every single block, span never reached 1.0 again and the rate term never ran at all. The model
silently degraded to phase-only at Kp 0.01, which is a deliberately weak tracker that is only
safe BECAUSE tempo and rate are handled explicitly.

Holding anchorQn and solving for anchorNs keeps phase continuous and keeps the span. The
accumulated error from the old slope is absorbed into anchorNs, so the span now overstates the
baseline the remaining error was collected over and errorNs/span under-estimates the slope
error. That is the safe direction: it learns more slowly, never faster than the truth.

## 11. in `ms_clock_process()`

AND THE BASE IS DROPPED. The base has just moved discontinuously by up to
MS_MODEL_RESYNC_MS, and the residual below measures base-to-base steps - so letting this
block through would write the whole re-anchor jump into the figure that is supposed to
report how SMOOTHLY the base advances. One resync in a thousand blocks is 0.95 ms of pure
artefact, four times Live's raw block jitter, and it is what made the filter look useless
in Live while the wire was in fact clean.

## 12. in `ms_clock_process()`

CARRIED BACK INTO THE RATIO, which is the form that survives a tempo change. Clamped
because a runaway here would be silent and would wreck the output slowly: no pair of
crystals in a computer is 1000 ppm apart, so anything past that is a fault, not a
measurement.

## 13. in `ms_clock_process()`

WHAT THE OUTPUT ACTUALLY INHERITS, which is not the prediction error.

The first version of this accumulated errorNs - the model's distance from the observation -
and called it "after filtering". It is not: that is essentially the host's own jitter measured
a second way, which is why Live reported 150 microseconds of it against 232 of block jitter
and the filter looked far weaker than it is. The ticks are stamped from the BASE, so the
honest measure is how smoothly the base advances - the same period-error test, applied to the
modelled time instead of the observed time.

AND IT IS JUDGED AGAINST THE PREVIOUS BLOCK'S DURATION, not this one's. runQn has not yet had
this block's blockPpq added when predictedNs is computed above, so the step from the last base
to this one spans block n-1 - and subtracting block n's nominal duration instead reports the
DIFFERENCE BETWEEN TWO BLOCK SIZES as though it were a timing error.

Invisible with a fixed block size, which is every offline run here. In Live, which varies it,
it read as a residual of 122 % of the raw block jitter with a 5.267 ms worst case - 256 frames
at 48 kHz is 5.33 ms - while the wire itself was perfectly steady. msStats had the identical
fault in its raw figure, so BOTH numbers were inflated and the pair still looked plausible.

## 14. in `ms_clock_process()`

A PHASE ACCUMULATOR, NOT A SEARCH FOR TICK POSITIONS INSIDE [start, end).

The obvious implementation - find every multiple of 1/24 that falls in this block's musical
span - has a fault that only shows at a loop boundary, and it showed here as an outlier every
96 ticks: exactly one bar of 4/4 at 24 PPQN. The tick at the loop END and the tick at the loop
START are the SAME musical moment, so a range search emits both and the pair arrives about
2 ms apart instead of 19.2. Measured before this change: RMS 1.71 ms, worst -18 ms, with the
outliers landing 96, 96, 96 ticks apart - which is what said it was structural rather than
noise.

Accumulating phase cannot duplicate a boundary tick, because it never revisits one. It simply
carries however much of a tick was left over into the next block, wrap or no wrap.

THE ASSUMPTION, worth stating: the loop length is a whole number of ticks. That holds for any
bar- or beat-aligned loop, which is every loop anyone sets in practice. A loop of some
arbitrary fractional length would put the grid slightly out after each wrap.

## 15. in `ms_clock_process()`

A CATCH-UP TICK: one the compensation has asked for before the block that decided it could
possibly send it. Only the head of a run produces these - see the phase note above - but
the offset MUST be tested rather than assumed positive, because it is about to be cast to
an unsigned type where a negative would become an enormous future timestamp and the tick
would simply never be heard.

## 16. in `ms_clock_process()`

READ AFTER the send, not before: what is wanted is how much future was left once the tick
was actually in CoreMIDI's hands, and the send itself takes time.

A CATCH-UP TICK IS NOT MEASURED. It was knowingly stamped at the present, so its commit
margin is zero by construction and its interval is not a tick period - feeding it to the
statistics would put a permanent outlier in the worst case at the start of every run and
report a defect that is really the compensation doing its job.
