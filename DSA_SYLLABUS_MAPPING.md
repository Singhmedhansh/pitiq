# PitIQ — DSA Syllabus Mapping (revision 2: C17)

Every implementation below is written from scratch in ISO C17 (`engine/src/dsa/*.c`) with structs, pointers and functions, and has a real job in the simulator or the tools around it (the graph, for instance, is used to explore and analyse circuits; cars move through the circular sector list). Each is covered by the Unity tests in `engine/tests/`, which group related structures into nine files (`test_lists.c`, `test_stacks_queues.c`, `test_heaps_sort.c`, `test_trees.c`, `test_graph_hash.c`, `test_core.c`, `test_race.c`, `test_strategy.c`, `test_editor.c`).

## 1. How we count

To report honestly, *families* (the abstract structure) are counted separately from *implementation variants* (distinct C modules) and *algorithms*.

| Family | Implementation variants (separate `.c` files) | Count |
|---|---|---|
| Linked list | singly `slist.c`, doubly `dlist.c`, circular `clist.c` | 3 |
| Stack | array `array_stack.c`, linked `linked_stack.c` | 2 |
| Queue | simple `simple_queue.c`, circular `circular_queue.c`, priority `priority_queue.c` | 3 |
| Heap | binary heap `binary_heap.c` (one module, configurable MIN or MAX order) | 1 |
| Tree | N-ary `nary_tree.c`, binary search tree `bst.c`, AVL `avl.c` | 3 |
| Graph | adjacency list `graph_list.c`, adjacency matrix `graph_matrix.c` | 2 |
| Hash table | separate chaining `hash_chaining.c`, open addressing `hash_open.c` | 2 |
| **Total** | **7 families** | **16 variants** |

| Algorithms (separate from structures) | Module |
|---|---|
| Heap sort; bubble sort (benchmark baseline only) | `sort.c` |
| Pre-order, in-order, post-order (recursive), level-order (queue-based) traversals | `traversal.c` |
| Breadth-first search, depth-first search (explicit stack) | `graph_search.c` |
| Stack-based backtracking with branch-and-bound | `strategy/strategy_search.c` |
| Bounded top-K selection (max-heap) | `strategy/strategy_search.c` using `binary_heap.c` |

| Supporting (Unit I memory topics) | Module |
|---|---|
| Abstract data types: Driver, Race, Tyre, PitStop | `adt/*.c` |
| Static allocation: fixed pool with free list | `core/fixed_pool.c` |
| Dynamic allocation: counted `malloc`/`calloc`/`realloc`/`free` | `core/memory.c` |

The priority queue is listed as a queue variant because the syllabus lists it in Unit III; internally it is a thin, separately tested wrapper around `binary_heap.c` that adds the event ordering key and insertion sequence numbers.

## 2. Unit I — Linked lists and ADTs

| Item | C implementation | Job in PitIQ | Operations | Where to see it |
|---|---|---|---|---|
| ADTs | `Driver`, `Race`, `Tyre`, `PitStop` structs with access functions; fields documented as private by convention | Driver state, race configuration, tyre set, a single pit stop | create, query, update, destroy | DSA Lab → ADTs; CLI `inspect drivers`, `pits VAR` |
| Singly linked list | `SList` of `PitStop` nodes, head + tail pointers | Each driver's pit-stop history | append O(1), insert at position, delete by lap, search, traverse | Race Control driver panel; CLI `pits VAR` |
| Doubly linked list | `DList` of `DriverRef` nodes | Live standings; overtake = adjacent swap O(1); retirement = unlink O(1) | insert, delete, swap adjacent, forward and backward traversal, search | Timing tower; CLI `standings` |
| Circular linked list | `CList` of `Sector` nodes | Circuit sectors; `car->sector = car->sector->next` wraps at the line | insert, delete, one-lap traversal, search | Circuit Explorer; CLI `inspect sectors` |
| Static allocation | `FixedPool` — `RaceEvent nodes[POOL_CAPACITY]` + free list | Event nodes: no `malloc` during a race | acquire, release, occupancy | DSA Lab memory panel; CLI `inspect pool` |
| Dynamic allocation | `pitiq_malloc` etc. | Pit stops, tree nodes, hash entries | counted allocate/free, failure injection | DSA Lab memory panel; CLI `inspect pool` (also prints the allocation counts) |

## 3. Unit II — Stacks

| Item | C implementation | Job | Operations | Where |
|---|---|---|---|---|
| Array stack | `ArrayStack` (fixed capacity array + top index; overflow returns `false`) | Undo history; DFS frontier in strategy search | push, pop, peek, is_empty, is_full | Strategy Lab undo; CLI `strategy VAR` (reports the peak stack depth) |
| Linked stack | `LinkedStack` (singly linked, push/pop at head) | Redo history | push, pop, peek | Strategy Lab redo |
| Undo / redo | two stacks; a new edit clears redo | Every strategy-configuration edit | apply, undo, redo | Strategy Lab toolbar |
| Backtracking | explicit-stack DFS over the strategy tree, pruning invalid and dominated branches | Pit-strategy exploration | push children, pop, prune, backtrack | Strategy Lab tree; DSA Lab stack trace |

## 4. Unit III — Queues

| Item | C implementation | Job | Operations | Where |
|---|---|---|---|---|
| Simple queue | `SimpleQueue` (array, front/rear indices) | Engine outbox of frame updates; shows the "false full" problem in a benchmark | enqueue, dequeue, traverse | DSA Lab; Performance; CLI `inspect outbox` |
| Circular queue | `CircularQueue` (array, front, count, capacity; reject and overwrite modes) | Rolling telemetry: last 12 sector times per driver | enqueue, dequeue, overwrite, traverse | Race Control driver panel (latest sector times); CLI `inspect telemetry VAR` |
| Priority queue | `PriorityQueue` over a MIN `BinaryHeap`; key `(time_us, event_class, car_id, sequence)` | Race event scheduling | insert, extract-min, peek, deterministic ties | Event feed; CLI `events` |

## 5. Unit IV — Trees

| Item | C implementation | Job | Operations | Where |
|---|---|---|---|---|
| N-ary tree | first-child / next-sibling `NaryNode` | Pit-strategy decision tree (materialised to a display depth) | add child, search, delete subtree | Strategy Lab tree |
| Binary search tree | `BstNode` keyed by lap time (µs), tie-break by (car, lap) | Lap records indexed by time (the unbalanced comparison for the AVL tree; `bst_minimum` and `bst_count_below` are implemented and tested, but the race tracks its fastest lap with a plain comparison) | insert, delete (leaf / one child / two children), search, min, range | DSA Lab; Performance; CLI `inspect bst` |
| Traversals | recursive pre/in/post; level-order with `SimpleQueue` | In-order = sorted lap times; level-order draws the strategy tree; post-order frees the N-ary and AVL subtrees (the BST is freed iteratively, by rotation) | all four | DSA Lab toggle; CLI `inspect bst`, `inspect avl` |
| Tree-based exploration | see Unit II backtracking | Recommended and alternative strategies | — | Strategy Lab; CLI `strategy` |

## 6. Unit V — Advanced structures

| Item | C implementation | Job | Operations | Where |
|---|---|---|---|---|
| Binary heap | `BinaryHeap` array with `order` field (MIN or MAX); items carry a composite integer key | MIN: event queue backbone. MAX, capacity K: top-K strategy ranking with the worst kept strategy at the root | insert, extract root, peek, build-heap O(n), replace-root | DSA Lab; CLI `events heap`, `strategy VAR top 5` |
| Heap sort | in-place on an array of keys | Starting-grid order; ranking the kept strategies; sorting benchmark samples; benchmark vs bubble sort | build-heap, sort | Performance; CLI `bench sort` |
| AVL tree | `AvlNode` with stored height | Balanced lap-time index | insert, delete, LL/RR/LR/RL rotations, search | DSA Lab; Performance (BST vs AVL) |
| Graph — adjacency list | `GraphList`: array of vertex records, each with a singly linked edge list | Circuit topology: corners, sector lines, pit entry, pit boxes, pit exit | add vertex/edge, neighbours | Circuit Explorer; CLI `inspect graph` |
| Graph — adjacency matrix | `GraphMatrix`: `int32_t *weights` of size V×V (metres; 0 = no edge) | Same circuit in matrix form | add edge, query edge | Circuit Explorer |
| BFS / DFS | queue-based BFS; explicit-stack DFS; neighbours visited in ascending vertex id | Pit-exit reachability, hop distance, connectivity | visit order, parent array | Circuit Explorer animation; CLI `inspect bfs 0`, `inspect dfs 0` |
| Hash — separate chaining | `ChainedHash`: bucket array of singly linked entries; rehash at load > 0.75 | Driver lookup by three-letter code | insert, find, erase, rehash, load factor | DSA Lab; Performance (vs linked-list lookup) |
| Hash — open addressing | `OpenHash`: linear probing with tombstones | Team lookup | insert, find, erase, probe counts | DSA Lab |

## 7. Memory ownership per structure

| Structure | Allocates | Owns nodes | Owns payload | Freed by |
|---|---|---|---|---|
| SList (pit history) | one node per append | yes | `PitStop` stored by value in the node | `slist_destroy` |
| DList (standings) | one node per driver | yes | no — `DriverRef` points into `Race.drivers` | `dlist_destroy` |
| CList (sectors) | one node per sector | yes | `Sector` by value | `clist_destroy` |
| ArrayStack | one array at create | yes (array) | items by value | `array_stack_destroy` |
| LinkedStack | one node per push | yes | items by value | `linked_stack_destroy` |
| SimpleQueue / CircularQueue | one array at create | yes | items by value | `*_destroy` |
| BinaryHeap / PriorityQueue | array, grows with `realloc` (doubling) | yes | event payload in `FixedPool`, released by the engine on pop | `binary_heap_destroy` |
| FixedPool | none (a fixed-size array inside `Race`) | yes | — | lifetime of `Race` |
| N-ary tree | one node per child | yes | `StrategyChoice` by value | `nary_tree_destroy` (post-order) |
| BST / AVL | one node per insert | yes | `LapRecord` by value | `bst_destroy` (iterative, by rotation, so a degenerate tree cannot overflow the stack) / `avl_destroy` (post-order) |
| GraphList | vertex array + edge nodes | yes | — | `graph_list_destroy` |
| GraphMatrix | one V×V array (`calloc`) | yes | — | `graph_matrix_destroy` |
| ChainedHash | bucket array + entry nodes | yes | no — values point to `Driver` | `chained_hash_destroy` |
| OpenHash | slot array | yes | no — values point to `Team` | `open_hash_destroy` |
| Race | drivers, teams, all of the above | yes | yes | `race_destroy` |

## 8. Complexity summary

| Operation | Time | Space |
|---|---|---|
| SList append (tail pointer) / search / delete by value | O(1) / O(n) / O(n) | O(n) |
| DList swap adjacent / unlink known node | O(1) | O(n) |
| CList advance | O(1) | O(n) |
| Stack push / pop (array may overflow; linked may fail allocation) | O(1) | O(n) |
| Simple queue enqueue / dequeue | O(1) (but space is not reused) | O(capacity) |
| Circular queue enqueue / dequeue | O(1) | O(capacity) |
| Heap insert / extract / build | O(log n) / O(log n) / O(n) | O(n) |
| Top-K offer (bounded max-heap) | O(log K), O(1) when rejected | O(K) |
| Heap sort / bubble sort | O(n log n) / O(n²) | O(1) extra |
| BST search / insert / delete | O(h): O(log n) average, O(n) worst | O(n) |
| AVL search / insert / delete | O(log n) | O(n) |
| BFS / DFS | O(V + E) list, O(V²) matrix | BFS O(V); DFS O(V + E) (its stack holds up to E + 1 entries) |
| Hash find (chaining / open addressing) | O(1) expected, O(n) worst | O(n + m) / O(m) |
| Strategy search | O(b^d) unbounded; at most node budget B ⇒ O(B) | O(b·d) stack + O(K) heap |

## 9. Optional extensions

| Item | Possible use | Decision |
|---|---|---|
| Dynamic programming | Optimal stint split for a fixed number of stops — comparison against tree search | Optional, after Phase 3 |
| Greedy | "Pit when tyre loss exceeds pit loss" baseline | Optional |
| Trie | Driver-name prefix search in the command palette | Optional |
| B-tree, B+ tree, splay tree | No real need at PitIQ's data sizes | Not planned |
