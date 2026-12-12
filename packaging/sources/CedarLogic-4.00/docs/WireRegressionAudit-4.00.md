# 4.00 preview 3 wire audit

The reported symptom was two junctions with endpoint dots but no connecting
line, particularly over longer distances and after changing themes.

## Confirmed failures and changes

- **Reroute precision:** the preview 2 pointer fix picked off-grid wires correctly,
  but fed floating hit-box edges into incremental route movement. Repeated drags
  followed by junction movement split collinear channels by about 1e-7 units.
  An aligned two-way-junction regression collapsed its route at step 7, leaving
  two zero-length endpoint segments. Picking now uses the actual pointer while
  movement uses exact half-unit offsets from a zero origin.
- **Rotated pins:** the approximate degree conversion left quarter-turn pins
  slightly off-grid. The aligned rotated regression still collapsed at step 21
  after fixing pointer offsets alone. Quarter turns now use exact sine/cosine
  values; arbitrary-angle rotations retain their existing behavior.
- **Interrupted gestures:** loss of the mouse grab left an unfinished route on
  screen. Undo during a held drag left an index into destroyed wire objects and
  crashed on the next motion. Ungrab rolls back held movements; rebuilding the
  model invalidates old movement state.
- **Theme rendering:** custom light palettes changed floating/unknown/conflict
  bus widths. Theme changes now preserve the original stroke weight.
- **Long-distance Fit:** the old minimum scale clipped a 500-unit circuit even after Fit. Fit and manual zoom now share a smaller lower limit.
- **Existing damaged files:** opening a route made entirely of zero-length
  segments between distinct saved pins rebuilds that route. Net IDs and pin
  associations remain intact. A notice marks the circuit modified for review;
  opening does not overwrite the original file. Existing noncollapsed routes
  are preserved.

## Regression coverage

`ctest --test-dir <build> --output-on-failure` includes:

- `qt_junction_route_stress`: 1,280 aligned-junction reroutes and 320 gate moves,
  both junction types, pin combinations and four orientations, interrupted undo,
  plus recovery of a saved 46-unit dot-only vertical wire.
- `qt_junction_rendering`: mouse-driven connections, distances through 500 world
  units, all four rotations, both junction types, 1,344 theme changes, live canvas
  pixels, direct rendering, undo/redo, save/reload and interrupted mouse grabs.
- `qt_frontend_invariants`: all logic states and bus weights across palettes.

The audit also runs the rendering regression through Qt/OpenGL under Xvfb with
Mesa software rendering and a single-CPU affinity, and runs the editor/rendering
regressions with AddressSanitizer and UndefinedBehaviorSanitizer. Leak checking
is disabled for the external Qt/graphics runtime; vptr checks are disabled because
the prebuilt Skia library omits RTTI. Results are recorded with local build logs.

The reproduced collapse is deterministic geometry corruption, not evidence that
a slower computer cannot render the wire. This audit cannot guarantee that every
possible wire bug or every hardware graphics-driver issue has been eliminated.

Windows checks run through Wine's Windows GUI backend under Xvfb. All 16 existing
regression executables pass, and the new route stress case passes. The full
1,344-cycle rendering run exceeded its 240-second Wine test limit without an
assertion report; the Windows rendering check uses all the same 56 arrangements
with three palette cycles each (168 switches). Linux retains the full 1,344-cycle
check in the regular suite, single-CPU OpenGL run and sanitizer run.

The user later confirmed the problem also occurs in 3.09. Running the aligned
junction test against unmodified 3.09 reproduced a collapse at rotation 90°,
step 21. The shared geometry, gesture, loading and Fit fixes are therefore also
backported to a separate 3.09 hotfix. Both versions additionally pass 1,200
ordinary-toggle/AND/LED branch reroutes and 120 gate moves at 12, 48 and 500-unit
spans. These are in addition to the 1,280 junction reroutes and 320 junction moves.
