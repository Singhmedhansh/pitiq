// "In the race" panel of the DSA Laboratory: for each structure, the job it
// does in PitIQ's simulated F1 race, why that structure fits, and one line a
// presenter can say. Keyed by the catalog entry id (catalog.ts).

export interface RaceUse { where: string; how: string }
export interface InRace { uses: RaceUse[]; why: string; say: string }

export const IN_RACE: Record<string, InRace> = {
  slist: {
    uses: [
      { where: 'Pit-stop history', how: 'Every driver has one list. When a car pits, a node (lap, tyre fitted, time lost) is appended at the tail, so the list reads in race order: stop 1 → stop 2 → stop 3.' },
    ],
    why: 'Stops are only ever added at the end and read from front to back. A tail pointer makes each append O(1), and the list is only as long as the stops the driver really made.',
    say: 'Each driver’s pit stops are a singly linked list. A new stop is appended at the tail in O(1), so the history is always in race order.',
  },
  dlist: {
    uses: [
      { where: 'Running order', how: 'P1 ↔ P2 ↔ P3 … each car’s node points to the car ahead and the car behind.' },
      { where: 'Overtake', how: 'When a car crosses a timing line ahead of the car in front, the two neighbouring nodes swap: six pointer writes, O(1).' },
      { where: 'Retirement', how: 'The car’s node is unlinked directly. The prev pointer means there is no search for the node before it.' },
    ],
    why: 'Overtakes always happen between neighbours, and the engine keeps a pointer to every car’s node, so the order updates in O(1) without re-sorting the whole field.',
    say: 'The running order is a doubly linked list. An overtake is a swap of two neighbouring nodes in O(1), and a retirement is an O(1) unlink.',
  },
  clist: {
    uses: [
      { where: 'Track sectors', how: 'S1 → S2 → S3 → back to S1. Each car holds a pointer to its current sector and moves one node on at every sector end.' },
      { where: 'Finish line', how: 'After S3 the next node is S1 of the next lap. The lap counter goes up, but the code needs no special case.' },
    ],
    why: 'A lap is a loop, so the structure is a loop: moving to the next sector is always O(1), with no “if this is the last sector, go back to the first” check.',
    say: 'The circuit’s sectors are a circular linked list. The last sector points back to the first, so a car simply keeps moving to the next node, lap after lap.',
  },
  stacks: {
    uses: [
      { where: 'Strategy search (array stack)', how: 'The depth-first search over pit plans uses an explicit stack instead of recursion: push partial plans, pop one, expand it, push its children.' },
      { where: 'Undo (array stack)', how: 'In the Strategy Lab every edit to your own plan is pushed; Undo pops the latest one, last in, first out.' },
      { where: 'Redo (linked stack)', how: 'An undone edit is pushed here so Redo can bring it back. A new edit clears the redo stack.' },
      { where: 'Circuit DFS', how: 'Depth-first search on the circuit graph uses the same array stack.' },
    ],
    why: 'Search, undo and redo all need “most recent first” (LIFO). The array stack is fixed-size and fast; the linked stack grows only as far as it is needed.',
    say: 'Stacks give us LIFO: the strategy search uses one instead of recursion, and the plan editor uses two for undo and redo.',
  },
  simple_queue: {
    uses: [
      { where: 'Engine outbox', how: 'Every update the page must show (an overtake, a pit stop, a flag) is enqueued by the engine and drained by the page each frame, oldest first, so Race Control lists events in the order they happened.' },
      { where: 'BFS and level-order traversal', how: 'Breadth-first search of the circuit graph and level-order traversal of the trees visit nodes in queue order.' },
    ],
    why: 'Events must reach the screen in the order they happened: first in, first out. Its weakness, “false full” once the rear reaches the end of the array, is shown in the demo and fixed by the circular queue.',
    say: 'A simple FIFO queue carries every race update from the engine to the screen in the order it happened.',
  },
  circular_queue: {
    uses: [
      { where: 'Rolling telemetry', how: 'Each driver keeps his last 12 sector times. A new time goes in at the rear; when all 12 slots are full, the oldest is overwritten.' },
    ],
    why: 'Telemetry only needs recent history in a fixed amount of memory. The indices wrap with (front + count) % capacity, so no slot is wasted and nothing is shifted.',
    say: 'Telemetry is a circular queue of 12: the newest sector time overwrites the oldest, in O(1) and in fixed memory.',
  },
  priority_queue: {
    uses: [
      { where: 'Race event queue', how: 'Every future event (a car finishing a sector, a pit stop, a safety car, a weather change) waits here with its time. The engine always takes the earliest next.' },
      { where: 'Discrete-event simulation', how: 'Pop the earliest event, jump the race clock to it, handle it, push that car’s next event. The race moves from event to event, not millisecond by millisecond.' },
      { where: 'Ties', how: 'Two events at the same time? Race control goes before cars, then the lower car number, then the order they were added, so the same seed always gives the same race.' },
    ],
    why: 'Events are added in any order but must come out in time order. A heap does both in O(log n).',
    say: 'The whole race is driven by a priority queue: the engine always pops the earliest event, handles it and schedules the next one.',
  },
  heap: {
    uses: [
      { where: 'Event queue (min-heap)', how: 'The storage behind the priority queue: the earliest event is always at the root.' },
      { where: 'Top 5 strategies (max-heap)', how: 'The strategy search keeps its 5 fastest plans with the slowest of them at the root. A new plan only has to beat the root to get in, and the root’s time is the cut-off for pruning branches.' },
      { where: 'Heap sort', how: 'Orders the starting grid, the kept strategies and the benchmark timing samples in O(n log n).' },
    ],
    why: 'Stored in an array (the children of i are at 2i+1 and 2i+2): insert and extract are O(log n), reading the root is O(1).',
    say: 'One heap, used two ways: as a min-heap it decides what happens next in the race; as a max-heap it keeps the best 5 strategies with the worst on top.',
  },
  nary_tree: {
    uses: [
      { where: 'Pit-strategy decision tree', how: 'The root is the race start. Each child is one decision: pit on this lap and fit this tyre (S, M or H). A path from the root to a leaf is one complete strategy.' },
      { where: 'Strategy Lab', how: 'Draws the tree the search really explored, with the best plan, the kept plans, and the pruned and illegal branches marked.' },
    ],
    why: 'A node can have any number of children (every pit lap × every tyre), so a binary tree does not fit. First-child / next-sibling links store any number of children with two pointers per node.',
    say: 'Every pit strategy is a path in an N-ary decision tree: each level is one more choice of pit lap and tyre.',
  },
  bst: {
    uses: [
      { where: 'Lap-time index', how: 'Every completed lap is inserted by its lap time. The leftmost node is the fastest lap of the race, and an in-order traversal lists all laps fastest first.' },
      { where: 'The problem it shows', how: 'Laps usually get faster as fuel burns off, so times arrive nearly sorted and a plain BST leans into a long chain. That is why the AVL tree is kept beside it.' },
    ],
    why: 'Ordered by time, so the fastest lap or “all laps faster than X” is a walk down the tree, O(height).',
    say: 'Lap times go into a binary search tree: the fastest lap is the leftmost node, and in-order traversal gives the laps fastest first.',
  },
  avl: {
    uses: [
      { where: 'Balanced lap-time index', how: 'The same laps as the BST, but after every insert, rotations keep the heights of each node’s two subtrees within 1 of each other.' },
      { where: 'Fastest lap', how: 'Still the leftmost node, now reached in O(log n) however the laps arrived.' },
    ],
    why: 'Laps arrive nearly sorted, so balancing is what keeps search at O(log n) instead of O(n). The Performance page measures the difference.',
    say: 'The AVL tree holds the same laps but stays balanced with rotations, so lookups stay O(log n) even when laps arrive in order.',
  },
  graph: {
    uses: [
      { where: 'Circuit layout', how: 'Corners, timing lines and the pit lane are vertices; the stretches of track between them are directed edges (one way, because cars only drive forward).' },
      { where: 'Pit-lane check (BFS)', how: 'BFS from the pit entry confirms that the pit exit can be reached, so a broken circuit is caught when it is built.' },
      { where: 'Circuit Explorer', how: 'Animates BFS (a queue, level by level) and DFS (a stack, one path as deep as it goes).' },
      { where: 'List vs matrix', how: 'The same circuit is stored both ways: the list uses O(V + E) memory, the matrix O(V²) but answers “is there an edge?” in O(1).' },
    ],
    why: 'A circuit is a network of points joined by one-way track, which is exactly a directed graph.',
    say: 'Each circuit is a directed graph. BFS proves the pit lane connects back to the track, and we store it as both an adjacency list and a matrix to compare them.',
  },
  hash: {
    uses: [
      { where: 'Driver lookup (separate chaining)', how: 'Driver code → driver record, e.g. “VER”. The FNV-1a hash picks a bucket and collisions join that bucket’s chain. Above a load factor of 0.75 the buckets double and every entry is rehashed.' },
      { where: 'Team lookup (open addressing)', how: 'Team code → team record. On a collision it tries the next slot (linear probing); a deletion leaves a tombstone so later searches do not stop early.' },
    ],
    why: 'The commands, the page and the engine all find cars by code. A hash table makes that expected O(1) instead of an O(n) search through the field.',
    say: 'Drivers and teams are found by code in hash tables, one with chaining and one with open addressing, so we can compare both collision strategies.',
  },
  memory: {
    uses: [
      { where: 'Event data (static pool)', how: 'The data for each race event lives in a fixed array inside the race, with a free list. Taking and returning a slot is O(1), so the race loop never calls malloc for events.' },
      { where: 'Counted allocator (dynamic)', how: 'Every malloc and free goes through a wrapper that counts them, so the tests prove nothing leaks and can make an allocation fail on purpose.' },
      { where: 'ADTs', how: 'Driver, tyre, pit stop, lap record, race event and strategy plan are record types with their own create and compare functions.' },
    ],
    why: 'Fixed memory where the size is known (events in flight) and counted dynamic memory everywhere else: fast, predictable and testable.',
    say: 'Race events use a static pool with a free list, so the hot loop never mallocs; everything else goes through a counted allocator the tests check for leaks.',
  },
};
