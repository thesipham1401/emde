# Concept Maps

Interactive concept maps for the AUTOSAR and Embedded C workspaces.

**Open `concept_maps.html` in any browser.** Single file, no internet needed, nothing to install.

## What's in it
Three maps, switchable via the tabs at the top:

| Tab | Contents | Reading direction |
|-----|----------|-------------------|
| **AUTOSAR** | 41 concepts, 7 groups | Why AUTOSAR exists → Classic layered stack → modules → Adaptive Platform → safety & security |
| **Embedded C** | 39 concepts, 6 groups | Machine model → language tools → correctness → bare metal → safety discipline → daily practice |
| **How They Connect** | 14 paired concepts | A C technique on the left, the AUTOSAR concept it becomes on the right |

Every concept carries a plain-language definition and a pointer to the workspace file that covers it, so the map doubles as an index into your notes.

## How to use it
- **Hover** a concept — traces its links and dims everything else.
- **Click** a concept — pins it and opens a panel with the definition, which notes cover it, and what it leads to / depends on. The panel's related concepts are clickable, so you can walk the graph.
- **Search** — filters to matching concepts.
- **Scroll** to zoom, **drag** to pan, **Reset view** to re-fit.

## Why a concept map helps
Linear notes teach topics one at a time; they don't show *structure*. Most of the difficulty in both these domains is relational — knowing that `volatile` sits between memory-mapped I/O and the atomicity problem, or that PduR sits between Com and CanIf, matters more than any single definition.

Two ways to use these for actual study rather than browsing:

1. **Explain-then-check.** Pick a node, say out loud what it means and what it connects to, *then* click it. Naming a concept's dependencies is a much stronger self-test than re-reading.
2. **Trace the spine.** In each map there's one path worth being able to walk from memory:
   - AUTOSAR: `Software Components → RTE → Com → PduR → CanIf → Can driver`
   - Embedded C: `volatile → atomicity → critical sections / barriers / ring buffer`
   - Bridge: any left-hand row to its right-hand counterpart

## Extending it
The three maps are plain data at the top of the file — a `MAPS` object with `columns` (each holding nodes with `id`, `label`, `def`, `refs`) and `edges` (`[from, to, relationLabel]`). Add a node to a column's array, add edges referencing its id, and reload. No build step.

Layout, colours, and spacing are computed from that data, so nothing needs repositioning by hand.
