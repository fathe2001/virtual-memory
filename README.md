# Virtual Memory with Hierarchical Page Tables

A C++ implementation of a **virtual memory system** built on top of a simulated physical memory, using **hierarchical page tables of arbitrary depth**. Built from scratch for the Operating Systems course (67808) at HUJI.

The library translates virtual addresses to physical addresses, handles page faults transparently, and implements a frame-allocation / page-eviction policy — all without any global variables or dynamic allocation.

## What it does

The user-facing API is just three functions:

```cpp
void VMInitialize();
int  VMread(uint64_t virtualAddress, word_t* value);
int  VMwrite(uint64_t virtualAddress, word_t value);
```

Internally, every read/write traverses a tree of page tables stored in the simulated physical RAM. When a translation step lands on an empty entry, the framework handles the page fault: it finds (or evicts) a frame, restores the page from disk, and patches the page-table tree on the way down.

## How translation works

A virtual address is split into one offset and `TABLES_DEPTH` page-table indices, each `log2(PAGE_SIZE)` bits wide:

```
   ┌────┬────┬────┬─────┐
   │ p₁ │ p₂ │ p₃ │  d  │   (TABLES_DEPTH = 3 in this example)
   └────┴────┴────┴─────┘
```

Each `pᵢ` indexes into one level of the tree. The root table always lives in **frame 0** (and is never evicted), which means a value of `0` in any non-root entry is a sentinel for "not present" — that's how page faults are detected.

## Frame selection / eviction

When a fault occurs, the code traverses the entire table tree once, ranking candidates with this priority:

1. **An empty table** — a frame whose rows are all `0`. Its parent's pointer is cleared and the frame is reused. No I/O needed.
2. **An unused frame** — frames are filled in order, so `(max_frame_index + 1)` is unused if it's still less than `NUM_FRAMES`.
3. **Cyclic-distance eviction** — if every frame is in use, evict the page `p` that maximises
   `min( NUM_PAGES − |target_page − p|, |target_page − p| )`.
   The chosen page is written back via `PMevict`, its parent pointer is cleared, and the freed frame is reused.

The traversal carefully avoids evicting any frame on the path being built right now (e.g. a fresh table just allocated for an ancestor of the target page).

## Constraints respected

- ❌ No global variables
- ❌ No dynamic allocation (no `new`, no `malloc`, no `std::vector` / `std::map`)
- ❌ No `<iostream>` (defines globals)
- ✅ Works for **arbitrary** values of `PAGE_SIZE`, `VIRTUAL_MEMORY_SIZE`, `PHYSICAL_MEMORY_SIZE` and `TABLES_DEPTH` defined in `MemoryConstants.h`

## Build

```bash
make
```

produces the static library `libVirtualMemory.a`. Link it with the course's `PhysicalMemory` implementation to run.

> **Note:** `VirtualMemory.h`, `PhysicalMemory.h`, `PhysicalMemory.cpp` and `MemoryConstants.h` are provided by the course and are **not** included in this repository.

## Files

| File | Purpose |
|---|---|
| `VirtualMemory.cpp` | Library implementation |
| `Makefile` | Builds `libVirtualMemory.a` |

## Authors

- Mubeen
- Fathi

## Course

Operating Systems (67808) — The Hebrew University of Jerusalem
