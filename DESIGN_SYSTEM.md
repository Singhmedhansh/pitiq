# PitIQ — Design System and UI Direction (revision 2)

Approved in Phase 0 review; unchanged except that code panels now show the C17 engine source. The native CLI follows the same writing rules (§8) in plain text.

## 1. Direction in one paragraph

PitIQ should feel like the software on a team's pit wall, printed on white: dense, calm, exact. The brief fixes the palette family (white and off-white, graphite, restrained racing red) and a light theme. Inside that, the personality comes from **motorsport's own visual language** rather than from generic dashboard chrome: marshal-flag colours that mean what they mean on track, timing-screen colour conventions (purple for overall best, green for personal best), the tyre compound rings, and a circuit drawn as one continuous line. The single memorable idea: **the circuit and the data structures are drawn in the same line language** — a car moving round the track and a node moving through a linked list look like the same kind of thing, because in PitIQ they are.

## 2. Colour tokens

| Token | Hex | Role |
|---|---|---|
| `paper` | `#FFFFFF` | Primary surface |
| `tarmac-050` | `#F3F4F2` | Off-white secondary surface (cool, not cream) |
| `rule` | `#D9DCDF` | Hairlines, table rules, panel borders |
| `graphite-600` | `#59606A` | Secondary text, axis labels (6.3 : 1 on white, 5.8 : 1 on tarmac-050) |
| `graphite-900` | `#1F2328` | Primary text (15.8 : 1 on white) |
| `racing-red` | `#C81E2B` | Primary action, focus ring, selected driver (5.7 : 1 on white, 5.2 : 1 on tarmac-050). Used sparingly: one red thing per view. |

**Semantic colours from the sport** (meaning is fixed; never decorative):

| Token | Hex | Meaning |
|---|---|---|
| `flag-yellow` | `#F2C200` | Safety car / yellow flag. Shown as a band, never as text colour |
| `flag-vsc` | yellow/graphite 45° hatch | Virtual safety car |
| `flag-green` | `#1B7F4B` | Green flag; personal best |
| `timing-purple` | `#7A3FB8` | Overall fastest (lap or sector) |
| `compound-soft` | `#D8262F` ring + "S" | Soft tyre |
| `compound-medium` | `#E3AE00` ring + "M" | Medium tyre |
| `compound-hard` | `#FFFFFF` fill, graphite ring + "H" | Hard tyre |

The soft-tyre red sits close to the action red, so compounds always carry their letter and ring shape; colour alone never encodes meaning (also required for colour-blind users).

**Team colours:** ten fictional teams. A categorical palette will be generated and validated for contrast and colour-vision deficiency with the dataviz validator in Phase 4, then frozen here.

## 3. Typography

| Role | Face | Setting |
|---|---|---|
| Everything (UI, headings, body, telemetry) | **Archivo** (variable: weight 100–900, width 62–125) | Body width 100; headings expanded (width 112–125) like livery lettering; dense tables semi-condensed (width 87); all numbers `font-variant-numeric: tabular-nums` |
| C source in the DSA Lab and CLI docs, pseudocode in Docs | **JetBrains Mono** | Code only — never used for labels or numbers |

One family carries the whole interface; its width axis does the work that a second display face would usually do. Both are open-font-licence and self-hosted through `next/font` so the demo works offline.

Scale (ratio 1.25, base 16 px): 12 · 13 (table) · 16 · 20 · 25 · 31 · 39 · 61 (overview hero only). Line length ≤ 72 characters for prose. Labels are sentence case. No all-caps eyebrows, no single-word colour accents in headlines.

## 4. Shape, space and elevation

- Spacing: 4 px base; steps 4, 8, 12, 16, 24, 32, 48, 64.
- Radius: 0 for tables and the timing tower, 2 px for controls, 4 px for panels. Nothing larger.
- Elevation: none by default. Panels are separated by `rule` hairlines and the `tarmac-050` surface. One shadow token, for floating menus only.
- No glassmorphism, no gradient washes, no decorative icons. Icons appear only where they are the conventional control (play, pause, step).

## 5. Layout

Engine pages share a **race strip**: a 40 px bar across the top showing lap, flag state, sim speed and seed. Its top edge is the flag band — it turns yellow under a safety car and hatched under a VSC, so the state of the race is readable from across the room during the demo.

```
Race Control (≥1280 px)
┌──────────────────────────────────────────────────────────────────────┐
│ PitIQ  Overview Race Strategy Lab Performance Circuits Docs          │
│▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓ flag band ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓│
│ Lap 23/53  Green  ◀ ▮▮ ▶ 4×  Seed 2026                                │
├──────────────┬──────────────────────────────────────┬────────────────┤
│ Timing tower │                                      │ Selected driver│
│ 1 VAR  S 12  │         circuit map (SVG)            │ telemetry      │
│ 2 OKA +1.2   │      cars as labelled dots,          │ sparkline (CQ) │
│ 3 …          │      sector colours, pit lane        │ tyre age, fuel │
│   (DLL)      │                                      │ pit history SLL│
│              │                                      ├────────────────┤
│              │                                      │ Pit call       │
├──────────────┴──────────────────────────────────────┴────────────────┤
│ Event feed (priority-queue order)                   │ Recommendation │
└──────────────────────────────────────────────────────────────────────┘
```

```
DSA Lab (≥1280 px)
┌──────────┬─────────────────────────────────────────┬─────────────────┐
│ Unit I   │ Doubly linked list — standings          │ C    dlist.c    │
│  SLL     │ Purpose line                            │  swap_adjacent  │
│  DLL ●   │ ┌─────────────────────────────────────┐ │  (active line   │
│  CLL     │ │ head ⇄ [VAR] ⇄ [OKA] ⇄ [LIN] ⇄ tail  │ │   highlighted)  │
│ Unit II  │ └─────────────────────────────────────┘ ├─────────────────┤
│  …       │ Step 3 of 7: back->prev = front->prev   │ Time  O(1)      │
│          │ |◀  ◀  ▮▮  ▶  ▶|   source: live race    │ Space O(n)      │
│          │                                         │ Ops: 6 ptr wr.  │
└──────────┴─────────────────────────────────────────┴─────────────────┘
```

Alignment: left-aligned throughout; numbers right-aligned in tables on tabular figures. Overview is the only page with a centred moment (the hero race).

Responsive: 1440 / 1024 / 768 / 390. Below 1024 the right column of Race Control moves under the map; below 768 the map becomes a straight-line "track progress" strip and controls stay reachable.

## 6. Motion

- **One orchestrated moment:** on Overview, the circuit line draws itself, then a real seeded race starts from the grid. That is the hero — not a stat block.
- Elsewhere motion only answers an action or shows a change of state: an overtake animates the two rows swapping in the timing tower; a DSA step animates the pointer that changed; a strategy recompute morphs the stint bars.
- Durations 120–240 ms, standard ease-out. Car movement is driven by simulation time, not CSS easing.
- `prefers-reduced-motion`: positions update without interpolation; the hero shows the circuit already drawn.
- Library: Motion (`motion/react`). React Bits is used only where a component passes three tests: restylable to these tokens, respects reduced motion, and shows information. Candidates to evaluate in Phase 4: a rolling counter for the lap number only, and an animated list for the event feed. Anything decorative (particles, glare, magnet cursors) is out.

## 7. Components (Phase 4 inventory)

Race strip · Flag band · Timing tower row · Compound badge · Gap cell · Sparkline · Stint timeline bar · Circuit map · Pointer-node diagram · Tree diagram · Heap array+tree dual view · Adjacency matrix grid · Hash bucket view · Step controller · Code panel with active-line highlight · Complexity card · Benchmark chart · Event feed item · Segmented control · Number input with stepper · Command palette (driver search).

## 8. Writing

Plain, specific, active. Buttons say what happens: "Start race", "Run benchmark", "Undo pit change". Engine-derived values are labelled "simulated". Empty states give a next step: "No pit stops yet. Stops appear here as the race runs." Errors say what failed and what to do: "The engine didn't load. Reload the page; if it fails again, your browser may block WebAssembly."

## 9. Review against generic defaults (what was changed and why)

| First instinct | Why it was generic | Revised to |
|---|---|---|
| Left sidebar nav + grid of rounded stat cards | The standard SaaS dashboard kit | Top nav + race strip; panels divided by hairlines; timing tower as the left column because that is where it sits on real timing screens |
| Monospace for all telemetry numbers | Monospace-for-data is a template tell | Archivo with tabular figures; monospace reserved for actual code |
| Uppercase tracked labels (very "motorsport") | All-caps eyebrows are the commonest generated-UI tell | Sentence-case labels in semi-condensed width |
| Big-number hero ("13 data structures") | Default hero treatment | A live race on the real engine as the hero |
| Red everywhere for "racing" feel | Dilutes the accent | One red element per view; the sport's own flag colours carry status |
