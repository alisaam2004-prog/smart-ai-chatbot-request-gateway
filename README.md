# HexaCoders — Smart AI Chatbot Request Gateway

**Data Structures (BAI/BCS-6105) — Open-Ended Lab 2**

A high-throughput request gateway that sits between university students and a
simulated AI chatbot model. It suggests questions while typing, reuses recent
answers from an LRU cache instead of calling the model again, solves arithmetic
itself, blocks abusive users with rate limiting, and processes urgent requests
first with a heap priority queue. Every core data structure is written from
scratch in C++ — no STL containers and no library sort functions are used for
the core logic.

| | |
|---|---|
| **Group** | HexaCoders (6 members) |
| **Group Leader** | Muhammad Sameer Ali (5112325020) |
| **Program** | BSCS, 3rd Semester |
| **University** | Ibadat International University Islamabad |
| **Course Instructor** | Miss Faiza Rafique |
| **Lab Instructor** | Mr. Muhammad Usman Ghani |

---

## Key Results

Measured by actually running the program on a simulated stream of
**50,000 chatbot requests** from 1,000 users over 10,000 stored prompts:

| Metric | Result |
|---|---|
| Requests processed | **49,413** |
| Cache hits | 37,093 |
| **Cache hit rate** | **79.2%** |
| Model calls made | 9,752 |
| Abusive flood requests blocked | 621 |
| Estimated cost saving | Rs 74,186 (simulated, Rs 2 per model call) |
| Unit / edge-case tests | **28/28 PASS** |
| Memory check | AddressSanitizer + UBSan clean |

Cache on/off comparison (5,000 requests): model calls drop from **4,689**
(cache off) to **1,096** (cache on).

### Sorting and Searching (n = 10,000, random data)

| Algorithm | Comparisons | Time |
|---|---|---|
| Bubble sort | 49,995,000 | 395.8 ms |
| Insertion sort | 24,916,819 | 20.5 ms |
| Selection sort | 49,995,000 | 55.0 ms |
| Merge sort | 120,600 | 1.18 ms |
| Quick sort | 178,854 | 1.00 ms |
| Heap sort | 235,455 | 1.26 ms |

Searching: linear search needs up to 10,000 comparisons, binary search only 14.
BST vs AVL: height 21 vs 13 on 2,000 prompts; on 1,000 sorted prompts the BST
degenerates to height 1,000 while the AVL stays at height 10.

---

## Features

- **Prompt suggestions** while typing, from BST + AVL trees with height comparison
- **LRU answer cache** (capacity 512): doubly linked list + hash table index,
  so repeated questions are answered instantly without a model call
- **Chat history** (singly linked list) and **model-server rotation**
  (circular linked list)
- **Circular queue** of waiting requests with a **rate limit** of
  20 requests/user/minute that blocks flooding users
- **Binary heap priority queue with ageing**, so urgent requests go first and
  no request starves forever
- **Back/forward conversation navigation** with two stacks
- **Arithmetic engine**: infix-to-postfix conversion and evaluation with
  brackets, powers and decimals, solved locally by the gateway
- **Topic graph** (adjacency list) with BFS recommendations for related topics
- **Recursive follow-up expansion** with a depth limit
- **Failure recovery** with an undo stack and invariant checks
- **Sorting/searching benchmark**: six sorting algorithms and linear/binary
  search measured on random, sorted and reversed data
- **Web dashboard** (`frontend/index.html`) showing live chat simulation,
  cache behaviour, queue/abuse handling and performance charts

## Data Structures Used

| Structure | Where it is used |
|---|---|
| Doubly linked list | LRU cache ordering |
| Singly linked list | Chat history, event log |
| Circular linked list | Model-server rotation |
| Circular queue | Waiting requests |
| Stack | Expression engine, back/forward, undo recovery |
| Binary heap | Priority queue with ageing |
| BST / AVL tree | Prompt prefix suggestions |
| Graph (adjacency list) + BFS | Topic recommendations |
| Hash table (chaining) | Cache index, user lookup |
| Recursion | Follow-up question expansion |

## How to Compile and Run

Requires a C++17 compiler (g++ or Visual Studio).

```bash
g++ -std=c++17 -O2 -o gateway src/main.cpp

./gateway --demo               # full demonstration, 50,000 requests
./gateway --tests              # 28 unit and edge-case tests
./gateway --benchmark          # large stream + sorting/searching results
./gateway --export data.json   # export data for the web dashboard
./gateway --interactive        # type questions, "suggest <prefix>", "stats", "exit"
```

In Visual Studio: create a console project, add `src/main.cpp`, and run with F5.
Pass a mode such as `--tests` in the project debugging arguments if needed.

### Dashboard

```bash
./gateway --export data.json
```

Then open `frontend/index.html` in a browser. The dashboard reads the exported
`data.json` and shows the chat simulator, cache hits/misses, queue and
rate-limit activity, module panels (M1–M6) and performance charts.

## Project Structure

```
.
├── README.md
├── src/
│   └── main.cpp                  Complete C++ system (modules M1–M6)
├── frontend/
│   └── index.html                Web dashboard (chat, cache, queue, charts)
├── data.json                     Data exported by the C++ program
└── docs/
    ├── OEL-Lab-2-Report.pdf      Lab report
    └── OEL-Lab-2-Presentation.pptx   Presentation slides
```

## Modules

| Module | Responsibility |
|---|---|
| M1 | Data loading, sorting and searching benchmarks |
| M2 | LRU cache, chat history, server rotation |
| M3 | Circular queue, rate limiting, back/forward stacks |
| M4 | Arithmetic expression engine (infix → postfix) |
| M5 | BST/AVL prompt suggestions, heap priority queue |
| M6 | Topic graph + BFS, validation, failure recovery, event log |

---

*Open-Ended Lab 2, Data Structures (BAI/BCS-6105), BSCS 3rd Semester,
Ibadat International University Islamabad.*
