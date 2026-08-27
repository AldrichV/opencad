# SOLIDWORKS 2025 compatibility program

This fork targets behavioral and workflow parity with the locally installed
SOLIDWORKS 2025 baseline (`33.5.0.0053`). OpenSCAD's script language remains a
supported automation surface, while the interactive model, document model, and
UI are expanded toward SOLIDWORKS workflows.

"Parity" is not declared from visual similarity. Each row needs a reproducible
workflow in SOLIDWORKS, the equivalent workflow in this fork, saved-document
round-trip coverage, and geometry/UI golden tests.

## Verification states

- `not-started`: no parity implementation exists.
- `foundation`: shared infrastructure exists, but the workflow is incomplete.
- `partial`: an end-to-end workflow exists with documented gaps.
- `verified`: automated and manual evidence covers the stated SOLIDWORKS 2025 workflow.

## Compatibility matrix

| Area | SOLIDWORKS workflow baseline | Current state | Verification gate |
|---|---|---:|---|
| Application shell | CommandManager, FeatureManager, PropertyManager, ConfigurationManager, DisplayManager | foundation | Dock/tab layout and command-state golden tests |
| FeatureManager | Ordered feature history, reference geometry, selection, rebuild state, suppression | foundation | Tree mirrors document model; bidirectional selection; rebuild/suppress tests |
| PropertyManager | Command-specific parameters, preview, accept/cancel | foundation | Selection/source binding tests; parameter round-trip and cancel/undo tests |
| Sketcher | 2D/3D sketches, inference, relations, dimensions, fully-defined state | foundation | Constraint-solver corpus and interaction recordings |
| Part features | Extrude, revolve, sweep, loft, cuts, fillet, chamfer, shell, draft, ribs, patterns, mirror, combine | foundation | Parametric edit/rebuild and geometry golden tests |
| Reference geometry | Planes, axes, points, coordinate systems | foundation | Creation/edit/dependency tests |
| Direct editing | Move face, delete face, replace face, flex, deform | not-started | Geometry and selection regression suite |
| Multibody parts | Bodies, folders, boolean operations, save bodies | not-started | Body identity and feature-history tests |
| Assemblies | Components, mates, subassemblies, configurations, lightweight/resolved state | not-started | Mate solver and assembly round-trip suite |
| Drawings | Sheets, views, sections, details, dimensions, annotations, BOMs | not-started | Drawing regeneration and print/PDF golden tests |
| Configurations | Suppression states, dimensions, design tables, derived configurations | not-started | Cross-configuration rebuild matrix |
| Equations | Global variables, equations, linked values, evaluation order | not-started | Dependency/evaluation corpus |
| Sheet metal | Base flange, edge flange, bends, hems, flat patterns, bend tables | not-started | Fold/unfold and manufacturing export tests |
| Weldments | Structural members, trim/extend, cut lists, weld beads | not-started | Cut-list and profile-placement tests |
| Surfacing | Boundary, loft, fill, knit, trim, extend, offset, thicken | not-started | Surface topology and continuity tests |
| Mold tools | Parting lines/surfaces, tooling split, draft/undercut analysis | not-started | Tooling-body and analysis golden tests |
| Motion | Motors, contacts, gravity, results | not-started | Deterministic motion benchmark suite |
| Import/export | STEP, IGES, Parasolid, STL, 3MF, DXF/DWG and neutral assembly formats | partial | Published-format round-trip corpus |
| SOLIDWORKS documents | SLDPRT, SLDASM, SLDDRW via legally available interoperability surfaces | not-started | Versioned document corpus and fidelity report |
| API/automation | Macros, document/feature APIs, event model | foundation | API contract and sample automation suite |
| Undo/rebuild/errors | Transactional undo, rollback, rebuild indicators, diagnostics | not-started | Command-by-command undo/rebuild fault tests |
| Performance | Large parts, assemblies, drawings, background rebuild | not-started | Repeatable local benchmarks against baseline |

## First vertical slice: FeatureManager

The first implementation uses the evaluated `AbstractNode` graph as its source
of truth. It adds:

1. A persistent FeatureManager dock with SOLIDWORKS-style reference entries.
2. Evaluated model features with deterministic display names.
3. Hierarchical model-tree display and filtering.
4. Node-ID-based selection into the existing editor path, plus synchronization
   when a node is selected from the viewport.
5. GUI tests for evaluated-tree reflection and node activation.

The default part folders and reference geometry now follow the sequence
measured from installed SOLIDWORKS 2025 SP5 through its automation API. The
captured rectangle/Boss-Extrude baseline is stored in
`doc/solidworks-baselines/part-rectangle-boss-extrude.json`, and a GUI
regression test locks the manager tree to that ordering.

The next FeatureManager increments are chronological feature ordering,
suppression/rebuild states, drag-to-rollback, rename persistence, context
commands, and a document model that is no longer regenerated solely from text.

## Second vertical slice: PropertyManager

The PropertyManager uses the selected evaluated node as its source of truth and
is tabbed with the FeatureManager in the left manager pane. It currently shows
the node definition, type, source location, dependency path, child count, and
node identity. Edit Definition returns through the existing source-navigation
path, keeping viewport, tree, property panel, and editor selection synchronized.

The next PropertyManager increment is an editable parameter schema with live
preview and transactional accept/cancel behavior.

## Third vertical slice: parametric sketch kernel

The first headless sketch document establishes stable point, line, and
constraint identities; horizontal, vertical, coincident, distance, and fixed
relations; coupled numerical solving; degree-of-freedom reporting; conflict
rollback; and closed-profile generation as OpenSCAD polygon source. Catch2
tests cover fully constrained and under-constrained sketches, conflicting
dimensions, transactional rollback, and open/closed profile handling.

The interactive sketch workbench now replaces the 3D viewport while editing and
adds line chaining with endpoint snapping, horizontal/vertical inference,
rectangle creation, selection, Smart Dimension, Fix, constraint-state feedback,
and transactional accept/cancel. Finishing a supported closed profile commits a
persistent Sketch feature to the active part history and returns to the 3D view.

Native circles now participate in the same constraint solve rather than being
flattened to polygon points. Center coordinates and radius contribute degrees of
freedom; Radius and Fix relations can fully define the circle; Smart Dimension
edits radius; and circular profiles rebuild directly through part extrudes.

The next sketch increment adds arcs, trim/extend, relation glyphs, dragging with
live solve, construction geometry, multiple contours, and plane orientation.

## Fourth vertical slice: ordered part features

The part document adds a persistent ordered feature history independent of the
generated source. Sketch, Boss-Extrude, and Cut-Extrude features have stable
identities and names; extrudes reference their profile sketch and expose depth,
blind/mid-plane end condition, and reverse direction. Rebuild applies additive
and subtractive features in chronological order and emits deterministic
OpenSCAD source. Suppressed sketches invalidate dependent features, suppressed
solid features are skipped, and invalid profiles or cuts without an earlier
body produce feature-specific rebuild errors. Catch2 tests cover parameter
edits, suppression, dependency failures, additive/subtractive ordering, and
open-profile rejection.

## Fifth vertical slice: native feature workflow integration

The interactive workflow now stores one native part history per editor tab.
Finishing a sketch creates or updates a persistent Sketch feature instead of
discarding the constraint document. FeatureManager selection is synchronized
with a native PropertyManager definition, and Edit Definition reopens a sketch
or edits an extrusion depth. Extruded Boss/Base and Extruded Cut commands use a
selected sketch, validate a copied candidate history, and commit only after a
successful rebuild. Suppress/Unsuppress follows the same transactional path.
Generated OpenSCAD is isolated between explicit part-history markers so rebuilds
replace only owned source while preserving user-authored code outside the block.

The next part-feature increment adds saved native history, undo integration,
end-condition and direction controls in a command PropertyManager, live geometry
preview, and revolve, sweep, loft, fillet, chamfer, shell, draft, rib, pattern,
mirror, and combine.

## Constraints that must remain explicit

- Dassault Systèmes code and proprietary assets are not copied.
- Proprietary document fidelity must use legally available APIs or licensed
  interoperability components.
- Add-in parity (Simulation, CAM, Routing, Electrical, PDM, Visualize) is tracked
  separately from the base modeling product and must be verified only when the
  corresponding licensed baseline is available.
