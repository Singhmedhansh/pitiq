# Viva guide

Likely questions, short correct answers, and where to point in the code. File paths are relative to `engine/`. Each structure's header (`include/pitiq/…`) has a comment per function giving purpose, time and space complexity, and ownership.

---

## The project in two sentences

PitIQ simulates a Formula 1 race as a **discrete-event simulation**: future events wait in a binary min-heap ordered by time, and the engine repeatedly takes the earliest, applies it, and schedules what follows. Each part of the race is held in the data structure that suits its access pattern, and every structure is written in ISO C17 and can be watched in the browser through WebAssembly.

---

## Unit I: pointers, ADTs, memory, linked lists

**Why C17 and not C++?** The faculty required C. It also makes memory ownership explicit: there are no destructors and no STL, so every allocation and free is visible and testable.

**How is memory managed?** Every allocation goes through `pitiq_malloc` / `pitiq_calloc` / `pitiq_realloc` / `pitiq_free` in `src/core/memory.c`. These count live allocations, so a test can assert that nothing leaked. They can also be told to fail after *n* allocations (`pitiq_fail_allocation_after`).
- Tests use that to prove every structure handles `NULL` from malloc without leaking or crashing. `test_sim10…` creates and destroys a whole race 1,000 times and also fails each allocation in turn.
- The rule is that **a container owns its nodes**: `*_destroy()` frees them all (ARCHITECTURE.md §4).

**Where is static allocation?** Race events come from a `FixedPool` (`src/core/fixed_pool.c`): a fixed-capacity array of 128 slots, its size known at compile time, embedded in the `Race` struct, with an index-based free list. There is no `malloc` per event; taking and returning a slot are O(1), and the pool cannot fragment. (Strictly it is not *static storage*, because the `Race` itself is allocated once with `pitiq_calloc`; it is fixed-size allocation.) Pit stops, tree nodes and hash entries are allocated dynamically, for contrast.

**Singly linked list (`dsa/slist.c`).** A driver's pit-stop history. Append is O(1) because a tail pointer is kept; the list is only ever walked forward.

**Doubly linked list (`dsa/dlist.c`).** The running order. Why doubly linked?
- An overtake swaps two *adjacent* nodes, and that needs the node before and the node after. With `prev` pointers, the swap is O(1) with **6 pointer writes**.
  - The 4 neighbour links: before→next, after→prev, and the outer links of both nodes.
  - The 2 links between the swapped pair.
  - If either node is the head or the tail, the list's own head/tail pointer is written instead of a missing neighbour's link.
- A retirement unlinks a node in O(1).
- An array would need O(n) shifting for a retirement, and a singly linked list would need an O(n) walk to find the previous node.
- Point to: `dlist_swap_adjacent`. Count the six writes in the code: before→next (or head), back→prev, back→next, front→prev, front→next, after→prev (or tail). Its test checks the counter the function keeps, which is incremented beside each pair of writes.
- Be ready for: "swapping two adjacent array elements is O(1) too, with 2 writes." True. The list's real advantage is that every car keeps a stable node (`standing_node[]`), so a retirement unlinks in O(1) and nothing else moves; in an array a retirement shifts every car behind it.

**Circular linked list (`dsa/clist.c`).** The sectors of a lap. The last sector links back to the first, so "next sector" never needs a special case at the finish line.

## Units II and III: stacks and queues

**Array stack vs linked stack.** Both are used in the plan editor (`src/strategy/strategy_editor.c`): undo is an array stack (capacity 64), redo is a linked stack. A new edit clears the redo stack.
- **Array stack:** O(1) push and pop, contiguous memory, fixed capacity.
- **Linked stack:** O(1) push and pop, no capacity limit, one allocation per push.

**Where is recursion avoided, and why?** The strategy search is depth-first, but it uses an **explicit array stack** instead of recursion. The search state is just the stack, so the search can stop after a batch of nodes and resume exactly where it left off. In the browser it runs in its own Web Worker, so the page would not freeze either way; batching is what lets it report progress, honour a node budget, and be abandoned when a newer request arrives. A recursive search cannot be paused halfway.

**Simple (linear) queue vs circular queue.**
- The linear queue (`dsa/simple_queue.c`) moves its front forward and wastes the slots behind it. When the rear reaches the end it reports *full* even though slots before the front are free: a "false full", which it counts. It does not move anything. The benchmark's linear-queue variant (in `bench/benchmarks.c`) shows the usual workaround: shifting every item back to the start, which costs O(n).
- The circular queue (`dsa/circular_queue.c`) wraps its indices with modulo, so no slot is wasted. It has two modes: *reject when full*, and *overwrite the oldest*. Telemetry uses overwrite, keeping the latest 12 sector times.
- Honest benchmark result: at our sizes there is no consistent difference (0.7× to 1.5× from size to size), because that shift happens only about 100 to 400 times per 100,000 operations (fewer at larger capacities).

**Priority queue.** Implemented on the binary heap and used for race events (min-heap by time). The engine's outbox of UI updates (overtakes, pit stops, flags), by contrast, is a plain simple queue: first come, first served is exactly what it needs.

## Units IV and V: trees and heaps

*(In this project's syllabus mapping the N-ary tree, BST and traversals are Unit IV; the binary heap, heap sort and AVL tree are Unit V.)*

**Binary heap (`dsa/binary_heap.c`).** A complete binary tree stored in an array: the children of slot *i* are 2*i*+1 and 2*i*+2, and the parent is (*i*−1)/2.
- Insert sifts up and extract sifts down; both are O(log n). Peek is O(1).
- The same code is a min-heap or a max-heap depending on one flag.
- **Event ordering key:** `(time_us, event_class, car_id, sequence)`. Equal times are broken by class, then car, then insertion sequence. The order is therefore total and deterministic: the same seed always produces the same race.

**Why a min-heap for events?** One extract-min plus one insert happens per event.
- An unsorted array (the benchmark's baseline) inserts in O(1) but must scan all n items to find the earliest.
- A sorted array finds it in O(1) but inserts in O(n).
- The heap does both in O(log n).

The Performance page measures it against the unsorted array: 28× faster at 10,000 pending events, natively. With a race's 20 to 30 events the difference is small; at 100 events the linear scan is even slightly faster (0.8×), which the benchmark shows.

**Bounded max-heap for top K (strategy).** We want the K *smallest* race times. We keep them in a **max**-heap of size K, so the root is the *worst* plan we are keeping.
- A new plan is compared with the root. If it is better, it replaces the root (`binary_heap_replace_root`) and sifts down: O(log K).
- Memory is O(K), however many plans are explored.
- A min-heap of all plans would need O(N) memory.

**Heap sort (`dsa/sort.c`).** Build a max-heap in O(n), then repeatedly swap the root to the end and sift down: O(n log n), in place, not stable. The benchmark harness sorts its timing samples with it, against bubble sort as the O(n²) baseline.

**N-ary tree (`dsa/nary_tree.c`).** The strategy decision tree. Each level is one stint; each child is a choice of (compound, pit lap). It is stored as **first-child / next-sibling**, so every node has exactly two pointers whatever its number of children.
- Be precise in the viva: the *search* walks this tree implicitly. Each partial plan is a frame on the explicit stack, so the search never needs the whole tree in memory. The `NaryTree` records the explored nodes (up to a display limit) so the Strategy Lab can draw them and run the traversals. Its data structure work is the display and traversal; the search's is the stack and the heap.

**BST vs AVL (`dsa/bst.c`, `dsa/avl.c`).** Both index laps by lap time.
- Lap times arrive nearly sorted. In the benchmark's data they fall about 1 ms per lap, as fuel burns off; in a real stint, wear pushes the other way. Sorted input in *either* direction is the worst case for a plain BST: it degenerates into a list. The benchmark measured height 7,567 at 10,000 laps.
- The AVL tree rebalances with single and double rotations, and stayed at height 14.
- Point to the rotation counters and the Lab trace, which shows each rotation after the node is linked.

**Traversals (`dsa/traversal.c`).** Pre-, in- and post-order are recursive. Level-order uses the simple queue. In-order traversal of the lap index gives laps sorted by time.

## Strategy search (applications of stacks, trees and heaps)

**What exactly does the search do?** (`src/strategy/strategy_search.c`)
1. Depth-first over the tree of plans, using the explicit stack.
2. At each node, compute the time so far plus an **admissible lower bound** for the rest of the race. The bound assumes the fastest compound, no tyre wear and no further stops. Prefix sums make the fuel effect O(1).
3. If that total cannot beat the K-th best plan kept so far, the whole subtree is skipped. This is **branch and bound**.
4. Complete plans that obey the rules are offered to the bounded max-heap.

**Why is the bound admissible?** Every real completion has tyre wear ≥ 0 and pit losses ≥ 0, and no compound is faster than the fastest one. So the bound can never exceed the true time, and pruning never discards a plan that would have made the top K.

**Is the answer optimal?** We never claim that. It is reported either as:
- **"Exhaustive within constraints"**: every plan within the stop and stint limits was considered or provably pruned; or
- **"Budget-limited — best found"**: the node budget ran out first.

It is the best *for this model*, and the model is a simplification.

**How do you know pruning is correct?** Two tests in `test_strategy.c`:
- an independent brute force on small races (8–15 laps, 1–3 stops) gives the same top-K times as branch and bound;
- at full race length (53 laps), the search returns the same top K with pruning on and off.

An independent reviewer also ran 400 randomised comparisons against brute force with no mismatch.

**What is the baseline?** A fixed rule with no search: the fewest equal stints that are legal, alternating medium and hard. At Monaco, the "one stop at half distance" plan is illegal, because 39 laps on mediums is past the tyre's limit. We found that bug through the benchmark.

## Unit V: hashing and graphs

**Separate chaining (`dsa/hash_chaining.c`).** Uses the FNV-1a hash of the driver code. Each bucket is a linked list, and the table rehashes to double the size above load factor 0.75. Expected O(1) lookup.

**Open addressing (`dsa/hash_open.c`).** Linear probing. Deletion leaves a **tombstone**, because emptying the slot would break the probe chain for keys inserted after it.

**Which is better?**
- Chaining degrades gracefully at high load and deletes simply.
- Open addressing is cache-friendly and needs no allocation per entry (only when the table is resized), but it clusters as the table fills.
- The Lab shows both on the same keys, with probe counts.

**Graphs (`dsa/graph_list.c`, `dsa/graph_matrix.c`, `dsa/graph_search.c`).** Each circuit is a directed graph: vertices are corners and sector lines, with a pit-lane branch.
- The **adjacency list** keeps sorted edge lists: O(V + E) space, and neighbour iteration costs O(degree).
- The **adjacency matrix** costs O(V²) space, and neighbour iteration costs O(V).
- **BFS** uses a queue and gives hop distances. **DFS** uses an explicit stack.
- The Circuit Explorer shows how many cells each representation read for the same search.
- `graph_reachable` (a BFS) reports whether the pit exit can be reached from the pit entry. It is shown with every search in the CLI (`inspect bfs`) and in the Circuit Explorer.

## Determinism, testing and engineering

**How is the simulation deterministic across machines?**
- Everything is integers: microseconds in `int64_t`, and probabilities in parts per 10,000.
- There is no floating point in the engine. The sigmoid and exponential functions are precomputed lookup tables.
- The random numbers come from PCG32 streams seeded with SplitMix64, one stream per purpose.

The result: gcc, clang and WebAssembly produce byte-identical event logs (120/120 comparisons).

**How is it tested?**
- 86 Unity test cases, plus golden-output CLI tests.
- They run four ways: gcc, clang, and each under AddressSanitizer and UndefinedBehaviorSanitizer.
- A native vs WASM equivalence check.
- Unit tests that the browser reads the C memory layout correctly.
- Playwright tests of every page, including accessibility checks and an offline run.

**How do you know the code shown in the browser is the code that runs?** The build embeds the SHA-256 of every `.c` file into the WASM. The Lab hashes the source it displays and compares the two, and the web build refuses to use a WASM built from different sources.

**Why are the benchmarks trustworthy?**
- Warm-ups are discarded.
- Every sample lasts at least 10 ms, so the timer's resolution doesn't matter.
- The reports give the median and IQR, never the best run.
- The operation counts are exact and do not depend on the machine.
- Both implementations must return the same answer.
- The browser's timer resolution is measured and displayed.

## Questions to be ready for

- *What happens if malloc fails?*
  - At creation, `race_create` returns `NULL` and frees anything partly built; a test fails every allocation in turn.
  - During a race, the race goes on. Lap-index entries that cannot be stored are counted (`lapIndexDropped`), and log entries beyond the log's capacity are skipped. A test makes every allocation fail mid-race and checks that the race still finishes with no leak.
- *Why `int64_t` microseconds?* A 2-hour race is 7.2 × 10⁹ µs, which overflows `int32_t`. Integers keep the results identical on every platform.
- *What is the complexity of one simulation step?*
  - O(log E) for the heap, where E is the number of pending events (about 20 to 30).
  - Plus O(1) list updates.
  - At each lap completion: the AVL insert, O(log L) for L laps so far, and the BST insert, O(h), which can be O(L) because that tree is not balanced (the point of the comparison).
  - Plus an occasional strategy re-plan, which is bounded by its node budget.
- *Limitations?* SIMULATION_MODEL.md §10. Simplified circuits, no fuel strategy choice, intermediate and wet tyres not modelled, and synthetic driver/team performance.
