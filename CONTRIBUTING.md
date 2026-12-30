# Contributing Guide — HexaCoders

**Project:** Smart AI Chatbot Request Gateway

**DSA Open Ended Lab 2 · BSCS 3rd Semester · Ibadat International University Islamabad**

This repository belongs to HexaCoders, maintained by the group leader. All 6 group members work in this
one repository as contributors, each on his/her own branch. Nobody pushes
directly to `main`. Work is merged into `main` only through a Pull Request
that the owner reviews.

## Team

| Member | Name | Role |
| --- | --- | --- |
| Member 1 (Owner) | Muhammad Sameer Ali (`alisaam2004-prog`) | Group leader, integration, final merge |
| Member 2 | Hammad Babar | Contributor |
| Member 3 | M Abdullah | Contributor |
| Member 4 | Musfira Ajmal | Contributor |
| Member 5 | Saim Anwar | Contributor |
| Member 6 | Muddasir Iqbal | Contributor |

Names, roll numbers and GitHub usernames are recorded in [TEAM.md](TEAM.md).

## Work Distribution

| Member | Module | Responsibility |
| --- | --- | --- |
| Member 1 — Muhammad Sameer Ali | M1 + Integration | Data handling, sorting and searching, final integration of all modules, repository owner |
| Member 2 — Hammad Babar | M2 | LRU cache (doubly linked list + hash index) and chat history |
| Member 3 — M Abdullah | M3 | Circular queue and rate limiting |
| Member 4 — Musfira Ajmal | M4 | BST / AVL prefix suggestions |
| Member 5 — Saim Anwar | M5 | Heap-based priority queue and topic graph with BFS |
| Member 6 — Muddasir Iqbal | M6 | Frontend dashboard, testing and presentation |

Every member must:

1. Upload his own module work through his/her own branch and Pull Request
   (commits must come from his/her own GitHub account, so contribution history
   is visible).
2. Write his own individual section in the report for the module he/she built.
3. Be able to explain and demonstrate his/her module in the viva / live demo,
   including small live changes if the instructor asks.

## Golden Rules

1. **No direct push to `main`.** `main` is the final, working version.
   Only the owner merges into it.
2. **One branch per member per task.** Never work on someone else's branch.
3. **Always pull the latest `main` before starting** new work, so your
   branch is not based on old code.
4. **Test before you push.** The program must compile and
   `./gateway --tests` must pass. A Pull Request that breaks the build
   will not be merged.
5. **Small, clear commits.** One logical change per commit, not one giant
   commit at the end.

## Branch Naming

Use this format:

```
member-name/module
```

Examples:

```
sameer/m1-sorting-searching
hammad/m2-lru-cache
abdullah/m3-rate-limit
musfira/m4-avl-tree
saim/m5-heap-graph
muddasir/m6-dashboard
```

Use your own first name (lowercase, no spaces) as shown above.

## Step-by-Step Workflow

### 1. Clone the repository (first time only)

```bash
git clone https://github.com/alisaam2004-prog/smart-ai-chatbot-request-gateway.git
cd smart-ai-chatbot-request-gateway
```

### 2. Get the latest code and create your branch

```bash
git checkout main
git pull origin main
git checkout -b hammad/m2-lru-cache
```

### 3. Do your work and test it

```bash
g++ -std=c++17 -O2 -o gateway src/main.cpp
./gateway --tests
./gateway --demo
```

### 4. Commit with a clear message

Commit message style: `Module: short description of the change`

Examples:

```
M2: add LRU cache eviction on capacity limit
M3: fix rate limit window reset
M4: add AVL left rotation
Docs: update my individual report section
```

```bash
git add .
git commit -m "M2: add LRU cache eviction on capacity limit"
```

### 5. Push your branch

```bash
git push -u origin hammad/m2-lru-cache
```

### 6. Open a Pull Request

1. Open the repository on GitHub.
2. GitHub will show a banner for your newly pushed branch —
   click **Compare & pull request**.
3. Base branch: `main` ← Compare branch: your branch.
4. Title: your module and what you did, e.g. `M2: LRU cache and chat history`.
5. In the description write:
   - What you built / changed
   - How you tested it (commands you ran and the result)
   - Anything the owner should check carefully
6. Click **Create pull request**.

### 7. Review and merge (owner)

- The owner (Muhammad Sameer Ali) reviews every Pull Request.
- If changes are needed, the owner comments on the Pull Request; the
  member pushes more commits to the **same branch** and the Pull Request
  updates automatically.
- Once the code compiles, tests pass and the work matches the module
  responsibility, the owner merges it into `main` and deletes the branch.

### 8. Stay in sync

After your Pull Request is merged, update your local copy before the
next task:

```bash
git checkout main
git pull origin main
```

## If You Get a Merge Conflict

1. Pull the latest `main` into your branch:

   ```bash
   git checkout hammad/m2-lru-cache
   git pull origin main
   ```

2. Open the conflicted files, keep the correct code, remove the
   `<<<<<<<`, `=======`, `>>>>>>>` markers.
3. Test again, then commit and push to the same branch.
4. If you are stuck, ask the owner before force-pushing anything.
   **Never force-push to `main`.**

## Report and Viva Responsibility

- Each member writes his own individual report section for his module and
  commits it through his/her own branch like code.
- Each member prepares his own module for the viva and live demo:
  how it works, its time complexity, and one small change he/she can make live.
- The final report, presentation and Classroom submission are integrated
  by the owner after all Pull Requests are merged.
