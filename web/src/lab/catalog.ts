// The DSA Laboratory's list of visualisers. Each entry points at live engine
// state (structure id in pitiq_api.c), at deterministic demonstration
// scenarios (engine/src/sim/lab_demos.c) and at the C regions to show.

export interface Complexity { operation: string; time: string; space?: string }
export interface LabEntry {
  id: string;
  unit: 'Unit I' | 'Unit II' | 'Unit III' | 'Unit IV' | 'Unit V';
  title: string;
  variants: string;
  purpose: string;
  live?: { which: number; perCar?: boolean; traceable?: boolean; captureHint?: string; label: string }[];
  demos: string[];
  regions: string[];
  complexity: Complexity[];
  traversal?: 'bst' | 'avl';
}

export const LIVE = { standings: 0, pitHistory: 1, sectors: 2, telemetry: 3, events: 4, pool: 5, bst: 6, avl: 7, driverHash: 8, teamHash: 9, graph: 10, matrix: 11, outbox: 12 };

export const CATALOG: LabEntry[] = [
  {
    id: 'slist', unit: 'Unit I', title: 'Singly linked list', variants: 'slist.c',
    purpose: 'Each driver’s pit-stop history. A stop is appended at the tail as it happens, so the list is always in race order; a tail pointer makes the append O(1).',
    live: [{ which: LIVE.pitHistory, perCar: true, traceable: true, captureHint: 'Waits for this car’s next pit stop.', label: 'Pit stops of the selected car' }],
    demos: ['slist'], regions: ['slist_append', 'slist_insert_at', 'slist_find_lap', 'slist_delete_lap'],
    complexity: [{ operation: 'Append (tail pointer)', time: 'O(1)' }, { operation: 'Insert at position', time: 'O(n)' }, { operation: 'Find by lap', time: 'O(n)' }, { operation: 'Delete by lap', time: 'O(n)' }, { operation: 'Memory', time: '', space: 'O(n)' }],
  },
  {
    id: 'dlist', unit: 'Unit I', title: 'Doubly linked list', variants: 'dlist.c',
    purpose: 'The live standings. An overtake swaps two neighbouring nodes (six pointer writes, O(1)); a retirement unlinks a node without searching for the one before it.',
    live: [{ which: LIVE.standings, traceable: true, captureHint: 'Waits for the next overtake anywhere in the field.', label: 'Race standings' }],
    demos: ['dlist'], regions: ['dlist_swap_adjacent', 'dlist_unlink', 'dlist_insert_after', 'dlist_find_code'],
    complexity: [{ operation: 'Swap two neighbours (overtake)', time: 'O(1)' }, { operation: 'Unlink a known node (retirement)', time: 'O(1)' }, { operation: 'Insert after a node', time: 'O(1)' }, { operation: 'Find a driver by code', time: 'O(n)' }, { operation: 'Memory', time: '', space: 'O(n)' }],
  },
  {
    id: 'clist', unit: 'Unit I', title: 'Circular linked list', variants: 'clist.c',
    purpose: 'The circuit’s sectors. The last sector points back to the first, so a car that finishes sector 3 follows next and is in sector 1 of the next lap: no special case for the finish line.',
    live: [{ which: LIVE.sectors, label: 'Sectors of this circuit' }],
    demos: ['clist'], regions: ['clist_advance', 'clist_append', 'clist_delete_index'],
    complexity: [{ operation: 'Advance to the next sector', time: 'O(1)' }, { operation: 'Append (after last)', time: 'O(1)' }, { operation: 'Delete by index', time: 'O(n)' }, { operation: 'Memory', time: '', space: 'O(n)' }],
  },
  {
    id: 'stacks', unit: 'Unit II', title: 'Stacks: array and linked', variants: 'array_stack.c, linked_stack.c',
    purpose: 'Undo (array stack, fixed capacity) and redo (linked stack) in the Strategy Lab; the array stack is also the frontier of the depth-first strategy search and of the circuit DFS.',
    demos: ['array_stack', 'linked_stack'], regions: ['array_stack_push', 'array_stack_pop', 'linked_stack_push', 'linked_stack_pop', 'strategy_editor_undo'],
    complexity: [{ operation: 'Push', time: 'O(1)' }, { operation: 'Pop', time: 'O(1)' }, { operation: 'Peek', time: 'O(1)' }, { operation: 'Memory (array)', time: '', space: 'O(capacity)' }, { operation: 'Memory (linked)', time: '', space: 'O(n)' }],
  },
  {
    id: 'simple_queue', unit: 'Unit III', title: 'Simple queue', variants: 'simple_queue.c',
    purpose: 'The engine’s outbox: every update the page must show is enqueued and drained each frame. Its demonstration shows the "false full" problem the circular queue solves.',
    live: [{ which: LIVE.outbox, label: 'Engine outbox (drained every frame)' }],
    demos: ['simple_queue'], regions: ['simple_queue_enqueue', 'simple_queue_dequeue'],
    complexity: [{ operation: 'Enqueue', time: 'O(1)' }, { operation: 'Dequeue', time: 'O(1)' }, { operation: 'Memory', time: '', space: 'O(capacity), slots before front are wasted' }],
  },
  {
    id: 'circular_queue', unit: 'Unit III', title: 'Circular queue', variants: 'circular_queue.c',
    purpose: 'Rolling telemetry: each driver keeps his last 12 sector times. When full, the oldest is overwritten. Indices wrap with (front + count) % capacity.',
    live: [{ which: LIVE.telemetry, perCar: true, traceable: true, captureHint: 'Waits for the selected car’s next sector.', label: 'Telemetry of the selected car' }],
    demos: ['circular_queue'], regions: ['circular_queue_enqueue', 'circular_queue_dequeue'],
    complexity: [{ operation: 'Enqueue (or overwrite)', time: 'O(1)' }, { operation: 'Dequeue', time: 'O(1)' }, { operation: 'Memory', time: '', space: 'O(capacity), every slot reused' }],
  },
  {
    id: 'priority_queue', unit: 'Unit III', title: 'Priority queue', variants: 'priority_queue.c over binary_heap.c',
    purpose: 'Every future race event (sector ends, pit stops, safety cars, weather) waits here. The earliest leaves first; ties are broken by event class, car and insertion number, so the race is deterministic.',
    live: [{ which: LIVE.events, traceable: true, captureHint: 'Records the next event: one extract-min and the insert of that car’s next event.', label: 'Pending race events' }],
    demos: ['priority_queue'], regions: ['priority_queue_push', 'binary_heap_insert', 'binary_heap_extract', 'binary_heap_sift_up', 'binary_heap_sift_down', 'race_process_one_event'],
    complexity: [{ operation: 'Insert an event', time: 'O(log n)' }, { operation: 'Remove the earliest', time: 'O(log n)' }, { operation: 'Peek', time: 'O(1)' }, { operation: 'Memory', time: '', space: 'O(n)' }],
  },
  {
    id: 'heap', unit: 'Unit V', title: 'Binary heap and heap sort', variants: 'binary_heap.c (min and max), sort.c',
    purpose: 'A min-heap orders race events; a bounded max-heap of capacity K keeps the K fastest strategies with the slowest kept one at the root; heap sort orders the starting grid, the kept strategies and the benchmark timing samples.',
    live: [{ which: LIVE.events, label: 'Event heap as a tree' }],
    demos: ['heap_sort', 'priority_queue'], regions: ['heap_sort', 'binary_heap_build', 'strategy_offer', 'binary_heap_sift_down'],
    complexity: [{ operation: 'Build heap (bottom-up)', time: 'O(n)' }, { operation: 'Insert / extract', time: 'O(log n)' }, { operation: 'Top-K offer (bounded max-heap)', time: 'O(log K), O(1) if rejected' }, { operation: 'Heap sort', time: 'O(n log n)', space: 'O(1) extra' }],
  },
  {
    id: 'nary_tree', unit: 'Unit IV', title: 'N-ary tree', variants: 'nary_tree.c (first-child, next-sibling)',
    purpose: 'The pit-strategy decision tree: each level is one more decision (which lap to stop, which tyre). The Strategy Lab draws the nodes the search really explored.',
    demos: ['nary_tree'], regions: ['nary_tree_add_child', 'nary_traversals', 'strategy_search_step'],
    complexity: [{ operation: 'Add a child (last-child pointer)', time: 'O(1)' }, { operation: 'Find by id (pre-order)', time: 'O(n)' }, { operation: 'Delete a subtree (post-order)', time: 'O(size of subtree)' }, { operation: 'Memory', time: '', space: 'O(n)' }],
  },
  {
    id: 'bst', unit: 'Unit IV', title: 'Binary search tree', variants: 'bst.c, traversal.c',
    purpose: 'Index of every lap, ordered by lap time: the leftmost node is the fastest lap and in-order traversal lists laps fastest first. Laps tend to arrive in improving order, which pushes a plain BST towards a list.',
    live: [{ which: LIVE.bst, traceable: true, captureHint: 'Records the next lap to be inserted.', label: 'All laps of this race' }],
    demos: ['bst'], regions: ['bst_insert', 'bst_search', 'bst_delete', 'bst_recursive_traversals', 'bst_levelorder'],
    complexity: [{ operation: 'Search / insert / delete', time: 'O(h): O(log n) average, O(n) worst' }, { operation: 'Traversals', time: 'O(n)' }, { operation: 'Memory', time: '', space: 'O(n)' }],
    traversal: 'bst',
  },
  {
    id: 'avl', unit: 'Unit V', title: 'AVL tree', variants: 'avl.c',
    purpose: 'The same lap index, kept balanced: after each insert or delete, rotations restore |height(left) - height(right)| <= 1 at every node, so searches stay O(log n) even for sorted input.',
    live: [{ which: LIVE.avl, traceable: true, captureHint: 'Records the next lap to be inserted, including any rotation.', label: 'All laps of this race' }],
    demos: ['avl'], regions: ['avl_insert', 'avl_rotations', 'avl_delete'],
    complexity: [{ operation: 'Search / insert / delete', time: 'O(log n)' }, { operation: 'One rotation', time: 'O(1)' }, { operation: 'Memory', time: '', space: 'O(n)' }],
    traversal: 'avl',
  },
  {
    id: 'graph', unit: 'Unit V', title: 'Graph: adjacency list and matrix', variants: 'graph_list.c, graph_matrix.c, graph_search.c',
    purpose: 'The circuit as a directed graph of corners, timing lines and the pit lane, stored both ways. BFS checks that the pit exit is reachable from the pit entry; the Circuit Explorer animates BFS and DFS.',
    live: [{ which: LIVE.graph, label: 'Adjacency list' }, { which: LIVE.matrix, label: 'Adjacency matrix' }],
    demos: [], regions: ['graph_list_add_edge', 'graph_bfs', 'graph_dfs'],
    complexity: [{ operation: 'BFS / DFS on the list', time: 'O(V + E)' }, { operation: 'BFS / DFS on the matrix', time: 'O(V²)' }, { operation: 'Edge test (matrix)', time: 'O(1)' }, { operation: 'Memory', time: '', space: 'list O(V + E), matrix O(V²)' }],
  },
  {
    id: 'hash', unit: 'Unit V', title: 'Hash tables', variants: 'hash_chaining.c, hash_open.c',
    purpose: 'Drivers are found by code in a table with separate chaining (rehashing above load 0.75); teams in an open-addressing table with linear probing and tombstones.',
    live: [{ which: LIVE.driverHash, label: 'Driver table (chaining)' }, { which: LIVE.teamHash, label: 'Team table (open addressing)' }],
    demos: ['hash_chaining', 'hash_open'], regions: ['chained_hash_insert', 'chained_hash_find', 'hash_fnv1a', 'open_hash_insert', 'open_hash_find'],
    complexity: [{ operation: 'Find / insert (expected)', time: 'O(1)' }, { operation: 'Worst case (all keys collide)', time: 'O(n)' }, { operation: 'Rehash', time: 'O(n), amortised O(1)' }, { operation: 'Memory', time: '', space: 'O(n + buckets)' }],
  },
  {
    id: 'memory', unit: 'Unit I', title: 'ADTs and memory allocation', variants: 'fixed_pool.c, memory.c, adt/*.c',
    purpose: 'Static allocation: race-event payloads live in a fixed array inside the Race struct with a free list, so the race loop never calls malloc for events. Dynamic allocation: every malloc goes through a counted wrapper that tests can make fail.',
    live: [{ which: LIVE.pool, label: 'Event pool and allocation counters' }],
    demos: [], regions: ['race_process_one_event', 'race_pit_stop'],
    complexity: [{ operation: 'Acquire / release a pool slot', time: 'O(1)' }, { operation: 'Pool memory', time: '', space: 'fixed: 128 events' }],
  },
];
