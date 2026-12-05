# Faculty demo guide

A 10-minute walkthrough that shows every syllabus unit working inside one running program. Each step names what to click, what the examiner will see, and which data structure is responsible.

**Before the demo**
- Open the site once while online, at least a minute beforehand. After that it works with no network: the service worker caches everything, engine included.
- Use Chrome or Edge, at a window at least 1280 px wide.
- Keep a terminal open with the native program built (`./build/pitiq`). It is the fallback if the browser misbehaves, and it proves the engine is C.
- Everything is seeded (default seed 2026), so the race unfolds the same way every time. You can rehearse exact moments.

---

## 1. Overview: one minute

Open `/`. The race is already running.
- **Point at the running order beside the map.** "This list is a doubly linked list in C. When a car passes another, two adjacent nodes are swapped with six pointer writes, O(1)."
- **Scroll to the first explainer and press Play.** The six pointer writes appear in three steps of two writes each. The caption names the C file and line for each step.
- **Second explainer.** "Every future event waits in a binary min-heap ordered by time. The root is always the next thing to happen."

## 2. Race Control: two minutes (Units I, II, III)

Open **Race Control**.
1. Press **Play**, then raise the speed to 16×. Cars move on the map, and the timing tower reorders on every overtake (the doubly linked list).
2. Press **Safety car** in the setup panel. The flag strip changes to Safety car, and the field compresses over a lap or two. The event feed shows cars changing plan: a safety car makes every running car search again from its current state (a cheap pit stop may now be worth it).
3. Click any driver in the tower. The driver panel shows:
   - pit-stop history: a **singly linked list**;
   - the latest sector times: a **circular queue** of capacity 12, where the oldest is overwritten.

   The lap chart is read from the **AVL tree** lap index (in-order).
4. Optional: press **Rain**. Every car loses about 9 s a lap and re-plans its stops. Wet tyres are not modelled, so nobody changes to them; say so if asked.

## 3. Strategy Lab: two minutes (Unit IV)

Open **Strategy Lab**.
1. A search for the selected car runs when the page opens. To repeat it, choose a car and press **Run search**. The engine builds an **N-ary tree** of pit plans, one level per stint, with an explicit **array stack** (iterative DFS).
   - **Branch and bound:** a subtree is cut when an admissible lower bound proves it cannot beat the K-th best plan found so far.
   - **Top K:** the K best plans are kept in a **bounded max-heap**. Its root is the worst plan kept, so a new plan is accepted or rejected in O(log K).
2. Point at the status line. It reads **"Exhaustive within constraints"** or **"Budget-limited — best found"**. It never says "optimal": the result is only as good as the model and its limits.
3. Show the tree view: kept, pruned and rejected nodes. Then choose a traversal (pre-order, post-order, level-order) and press **Play traversal** to watch the C traversal visit them. An N-ary tree has no in-order; that order belongs to the binary trees in the Lab.
4. In the plan editor, change a stint and press **Undo** and **Redo**. These are two stacks: an array stack for undo and a linked stack for redo.

## 4. DSA Laboratory: three minutes (all units)

Open **DSA Laboratory**. Pick structures from the left-hand index.
- Every structure has **Live** views (the current race, straight from the engine) and **Demo** views (short deterministic scenarios recorded by the C code).
- Choose **Binary heap → Demo**, then step forward. Each step is a real line of C: the line is highlighted in the source panel, and the picture is a snapshot taken at that line.
- Point at the green **Matches compiled engine** tag. The page hashes the C source it is showing (SHA-256) and compares it with the hashes compiled into the WebAssembly, so the code shown is the code running.
- **Doubly linked list → Capture the next operation.** The race runs until the next real overtake, then pauses with the trace of that swap.
- **AVL tree → Live → In-order.** This traverses the real lap index. In-order gives laps sorted by time.
- **Hash tables.** Compare separate chaining with open addressing (linear probing, tombstones) on the same keys.

## 5. Circuit Explorer: one minute (Unit V, graphs)

Open **Circuit Explorer**.
- Choose **Breadth-first**, then **Depth-first**. The visit order changes at the pit-lane branch. BFS uses the queue, DFS uses the explicit stack.
- Switch **Adjacency list ↔ matrix**. The table shows how many cells each one read for the same search, counted in C: O(V + E) against O(V²).

## 6. Performance: one minute

Open **Performance** and press **Run all benchmarks**. Quick mode finishes in a few seconds.
- Each card compares a simpler structure (A) against the chosen one (B). It reports the median and interquartile range, exact operation counts, and a check that both returned the same answer.
- Point out the honest result: linear vs circular queue shows **no consistent difference** at these sizes. The page explains why.

## 7. Native fallback: 30 seconds

In the terminal:

```
pitiq> race laps 20; standings; events heap; strategy VER top 3
```

Same engine and seed. At the same point the race state is identical to the browser's. Strategy results match when the search settings match: the CLI defaults to every lap and a 2,000,000-node budget, the Strategy Lab to every second lap and 500,000 nodes.

---

**If something goes wrong:** see [TROUBLESHOOTING.md](TROUBLESHOOTING.md). The quickest recovery is a page reload, which keeps the seed; otherwise switch to the native program.
