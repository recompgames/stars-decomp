# Pass 2 review: metrics (2026-12-25)

`python3 tools/readability.py`, on the working tree after the move into subject folders and the splits.

| Functions | Raw accesses | Placeholder names | Unnamed numbers | Without a tag line |
|---:|---:|---:|---:|---:|
| 957 | 0 | 0 | 0 | 0 |

- Layout: 50 source files in 8 folders (before: 34 `segNN.c`). 12 segments were split; 11 `*_shared.h` headers hold what the files of one segment share.
- The per-function table and `build/registry.c` were byte-identical before and after the move and the splits, so no tool lost a file or a function.
- Names that end in `_maybe`: 2 (`g_host_pending_a_maybe`, `g_host_pending_b_maybe`); before pass 2 there were 59.
