// Copies the engine's C source into the web app for the DSA Laboratory and Docs.
// Reads exactly the .c files compiled into pitiq.wasm (engine/src/**), records every
// /* @lab:begin NAME */ ... /* @lab:end */ region with its line numbers, and stores
// a SHA-256 of each file. At run time the page hashes the text it shows and compares
// it with the hashes compiled into pitiq.wasm (api_source_hashes_json), so it can
// prove the displayed code is the code that runs. The build fails if a region the
// DSA Lab needs is missing.
import { createHash } from 'node:crypto';
import { mkdirSync, readdirSync, readFileSync, statSync, writeFileSync } from 'node:fs';
import { basename, join, relative } from 'node:path';
import { fileURLToPath } from 'node:url';

const engine = fileURLToPath(new URL('../../engine/', import.meta.url));
const output = fileURLToPath(new URL('../src/lab/generated/sources.json', import.meta.url));
const REQUIRED = ['slist_append', 'slist_delete_lap', 'dlist_swap_adjacent', 'dlist_unlink', 'clist_advance',
  'array_stack_push', 'array_stack_pop', 'linked_stack_push', 'simple_queue_enqueue', 'circular_queue_enqueue',
  'binary_heap_insert', 'binary_heap_extract', 'binary_heap_sift_up', 'binary_heap_sift_down', 'priority_queue_push',
  'heap_sort', 'bst_insert', 'bst_delete', 'avl_rotations', 'avl_insert', 'nary_tree_add_child', 'graph_bfs', 'graph_dfs', 'graph_neighbours',
  'chained_hash_insert', 'chained_hash_find', 'open_hash_insert', 'open_hash_find', 'strategy_search_step', 'strategy_offer',
  'race_process_one_event', 'race_sector_end', 'strategy_editor_undo', 'bst_recursive_traversals', 'bst_levelorder'];

function walk(dir) {
  return readdirSync(dir).flatMap((name) => {
    const path = join(dir, name);
    return statSync(path).isDirectory() ? walk(path) : path.endsWith('.c') ? [path] : [];
  });
}

const files = {};
const regions = {};
for (const path of walk(join(engine, 'src')).sort()) {
  const text = readFileSync(path, 'utf8');
  const name = basename(path);
  files[name] = { path: relative(join(engine, '..'), path), sha256: createHash('sha256').update(readFileSync(path)).digest('hex'), text };
  const lines = text.split('\n');
  let open = null;
  lines.forEach((line, index) => {
    const begin = line.match(/@lab:begin\s+(\w+)/);
    if (begin) open = { name: begin[1], file: name, start: index + 2 };
    else if (/@lab:end/.test(line) && open) {
      regions[open.name] = { file: open.file, start: open.start, end: index };   // 1-based, inclusive
      open = null;
    }
  });
}
const missing = REQUIRED.filter((name) => !regions[name]);
if (missing.length) {
  console.error(`extract-source-regions: missing @lab regions: ${missing.join(', ')}`);
  process.exit(1);
}
mkdirSync(join(output, '..'), { recursive: true });
writeFileSync(output, JSON.stringify({ files, regions }));
console.log(`extracted ${Object.keys(regions).length} regions from ${Object.keys(files).length} C files`);
