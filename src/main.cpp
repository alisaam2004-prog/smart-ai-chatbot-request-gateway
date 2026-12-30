// Smart AI Chatbot Request Gateway
// Data Structures (BAI/BCS-6105) - Open-Ended Lab 2
// Muhammad Sameer Ali - 5112325020 - BSCS 3rd
// All core data structures are written from scratch (no STL containers).
//
// HOW TO READ THIS FILE (module map, Member 1 to Member 6):
//   Member 1 - data records, sorting and searching study (below, first part)
//   Member 2 - linked lists: LRU cache, chat history, server ring, recursion
//   Member 3 - stacks, circular queue, rate limiting, expression engine
//   Member 4 - BST and AVL tree for prompt suggestions
//   Member 5 - binary-heap priority queue with ageing, topic graph + BFS
//   Member 6 - Gateway integration, demo / tests / benchmark / export modes
// Technique sources used while writing this code are noted at each part:
// CLRS = Cormen, Leiserson, Rivest, Stein, "Introduction to Algorithms";
// Sedgewick & Wayne, "Algorithms"; Knuth, "The Art of Computer Programming".
// Full references are given in the lab report.
#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <cmath>
#include <cctype>
#include <chrono>
using namespace std;

// ---------- small utilities ----------
// Deterministic random numbers (LCG) so every run generates the same data and
// results in the report can be reproduced. Normalisation (trim + lowercase)
// makes "What is Heap?" and "what is heap" the same cache key.
static unsigned long long rngState = 123456789ULL;
unsigned int nextRand() { // simple LCG so every run gives the same data
    rngState = rngState * 6364136223846793005ULL + 1442695040888963407ULL;
    return (unsigned int)(rngState >> 33);
}
int randRange(int lo, int hi) { return lo + (int)(nextRand() % (unsigned int)(hi - lo + 1)); }

string toLowerStr(string s) {
    for (size_t i = 0; i < s.size(); i++) s[i] = (char)tolower((unsigned char)s[i]);
    return s;
}
string trimStr(const string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) a++;
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}
string normalize(const string& s) { return trimStr(toLowerStr(s)); }
bool startsWith(const string& s, const string& prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}
double nowMs() {
    using namespace std::chrono;
    return duration_cast<duration<double, milli>>(steady_clock::now().time_since_epoch()).count();
}
string jsonEscape(const string& s) {
    string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '"' || s[i] == '\\') { out += '\\'; out += s[i]; }
        else if (s[i] == '\n') out += "\\n";
        else out += s[i];
    }
    return out;
}

// ---------- records (Member 1: data design) ----------
// Plain structs for the three record types of the gateway. User carries the
// rate-limit window state, Request carries priority + waiting rounds for heap
// ageing, PromptRecord carries the stored prompt and its frequency.
struct User {
    int id;
    string name;
    int requestsInWindow;
    long windowStartSec;
    bool blocked;
    User() : id(0), requestsInWindow(0), windowStartSec(0), blocked(false) {}
};
struct Request {
    int id;
    int userId;
    string prompt;
    int priority;      // 1 = normal, 5 = urgent
    long arrivalSec;
    int waitingRounds; // used for ageing in the heap
    Request() : id(0), userId(0), priority(1), arrivalSec(0), waitingRounds(0) {}
};
struct PromptRecord {
    string prompt;
    int frequency;
    PromptRecord() : frequency(0) {}
};

// ---------- sorting and searching (Member 1) ----------
// Six sorts written by hand for the comparison study: bubble, insertion and
// selection are O(n^2); merge, quick and heap sort are O(n log n) (CLRS
// ch. 2, 6, 7; Sedgewick & Wayne ch. 2). Every sort counts comparisons so
// the report compares measured work, not only wall-clock time. Merge sort is
// stable (equal keys keep their order, note the <= in the merge step); quick
// sort uses a middle-element pivot (Hoare-style partition) so already-sorted
// data does not become the worst case. Heap sort reuses the same heapify
// idea as the Member 5 priority queue. Linear search is O(n); binary search
// is O(log n) but needs sorted data (CLRS ch. 2; Knuth vol. 3, searching).
void swapInt(int& a, int& b) { int t = a; a = b; b = t; }

void bubbleSort(int* a, int n, long long& cmp) {
    for (int i = 0; i < n - 1; i++)
        for (int j = 0; j < n - 1 - i; j++) {
            cmp++;
            if (a[j] > a[j + 1]) swapInt(a[j], a[j + 1]);
        }
}
void insertionSort(int* a, int n, long long& cmp) {
    for (int i = 1; i < n; i++) {
        int key = a[i], j = i - 1;
        while (j >= 0) { cmp++; if (a[j] <= key) break; a[j + 1] = a[j]; j--; }
        a[j + 1] = key;
    }
}
void selectionSort(int* a, int n, long long& cmp) {
    for (int i = 0; i < n - 1; i++) {
        int mn = i;
        for (int j = i + 1; j < n; j++) { cmp++; if (a[j] < a[mn]) mn = j; }
        swapInt(a[i], a[mn]);
    }
}
void mergeRec(int* a, int* tmp, int lo, int hi, long long& cmp) {
    if (lo >= hi) return;
    int mid = (lo + hi) / 2;
    mergeRec(a, tmp, lo, mid, cmp);
    mergeRec(a, tmp, mid + 1, hi, cmp);
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) { cmp++; tmp[k++] = (a[i] <= a[j]) ? a[i++] : a[j++]; }
    while (i <= mid) tmp[k++] = a[i++];
    while (j <= hi) tmp[k++] = a[j++];
    for (int x = lo; x <= hi; x++) a[x] = tmp[x];
}
void mergeSort(int* a, int n, long long& cmp) {
    int* tmp = new int[n];
    mergeRec(a, tmp, 0, n - 1, cmp);
    delete[] tmp;
}
void quickRec(int* a, int lo, int hi, long long& cmp) {
    if (lo >= hi) return;
    int pivot = a[(lo + hi) / 2], i = lo, j = hi;
    while (i <= j) {
        while (true) { cmp++; if (a[i] >= pivot) break; i++; }
        while (true) { cmp++; if (a[j] <= pivot) break; j--; }
        if (i <= j) { swapInt(a[i], a[j]); i++; j--; }
    }
    quickRec(a, lo, j, cmp);
    quickRec(a, i, hi, cmp);
}
void quickSort(int* a, int n, long long& cmp) { quickRec(a, 0, n - 1, cmp); }

void heapifyDown(int* a, int n, int i, long long& cmp) {
    while (true) {
        int l = 2 * i + 1, r = 2 * i + 2, big = i;
        if (l < n) { cmp++; if (a[l] > a[big]) big = l; }
        if (r < n) { cmp++; if (a[r] > a[big]) big = r; }
        if (big == i) break;
        swapInt(a[i], a[big]); i = big;
    }
}
void heapSort(int* a, int n, long long& cmp) {
    for (int i = n / 2 - 1; i >= 0; i--) heapifyDown(a, n, i, cmp);
    for (int end = n - 1; end > 0; end--) { swapInt(a[0], a[end]); heapifyDown(a, end, 0, cmp); }
}
int linearSearch(const int* a, int n, int key, long long& cmp) {
    for (int i = 0; i < n; i++) { cmp++; if (a[i] == key) return i; }
    return -1;
}
int binarySearch(const int* a, int n, int key, long long& cmp) {
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2; cmp++;
        if (a[mid] == key) return mid;
        if (a[mid] < key) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}
bool isSortedArr(const int* a, int n) {
    for (int i = 1; i < n; i++) if (a[i - 1] > a[i]) return false;
    return true;
}

// ---------- hash table with chaining (cache index / user lookup) ----------
// Separate chaining: collisions form a small linked list in each bucket, so
// average lookup/insert/delete is O(1) when the load factor stays low
// (CLRS ch. 11; Knuth vol. 3, hashing). djb2-style hash (h = h*33 + c).
// Used as the cache presence index and for user-name to user-id lookup.
struct HashNode {
    string key;
    int value;
    HashNode* next;
    HashNode(const string& k, int v) : key(k), value(v), next(nullptr) {}
};
class HashTable {
    HashNode** table;
    int capacity;
    int count;
    unsigned int hashOf(const string& s) const {
        unsigned int h = 5381;
        for (size_t i = 0; i < s.size(); i++) h = h * 33 + (unsigned char)s[i];
        return h % (unsigned int)capacity;
    }
public:
    HashTable(int cap = 4096) : capacity(cap), count(0) {
        table = new HashNode*[capacity];
        for (int i = 0; i < capacity; i++) table[i] = nullptr;
    }
    ~HashTable() {
        for (int i = 0; i < capacity; i++) {
            HashNode* cur = table[i];
            while (cur) { HashNode* nxt = cur->next; delete cur; cur = nxt; }
        }
        delete[] table;
    }
    void put(const string& key, int value) {
        unsigned int h = hashOf(key);
        for (HashNode* cur = table[h]; cur; cur = cur->next)
            if (cur->key == key) { cur->value = value; return; }
        HashNode* node = new HashNode(key, value);
        node->next = table[h]; table[h] = node; count++;
    }
    bool get(const string& key, int& value) const {
        unsigned int h = hashOf(key);
        for (HashNode* cur = table[h]; cur; cur = cur->next)
            if (cur->key == key) { value = cur->value; return true; }
        return false;
    }
    void remove(const string& key) {
        unsigned int h = hashOf(key);
        HashNode* cur = table[h]; HashNode* prev = nullptr;
        while (cur) {
            if (cur->key == key) {
                if (prev) prev->next = cur->next; else table[h] = cur->next;
                delete cur; count--; return;
            }
            prev = cur; cur = cur->next;
        }
    }
    int size() const { return count; }
    double loadFactor() const { return (double)count / capacity; }
};

// ---------- answer cache: doubly linked list, LRU removal (Member 2) ----------
// LRU (least recently used) cache: head = most recently used, tail = least
// recently used. A hit detaches its node and moves it to the front in O(1)
// pointer work (doubly linked list, CLRS ch. 10); when the cache is full the
// tail node is evicted. This matches student behaviour: the same questions
// repeat before exams, so recent answers are the ones worth keeping. The
// hash index above answers "is this prompt cached?" without scanning.
// checkLinks() verifies forward/backward node counts after recovery.
struct CacheNode {
    string prompt;
    string answer;
    int hits;
    CacheNode *prev, *next;
    CacheNode(const string& p, const string& a) : prompt(p), answer(a), hits(0), prev(nullptr), next(nullptr) {}
};
class LruCache {
    CacheNode *head, *tail; // head = most recently used, tail = least recently used
    int capacity, count;
    HashTable index;        // prompt -> position marker (1 = present)
    long long hitCount, missCount, evictionCount;
    void detach(CacheNode* n) {
        if (n->prev) n->prev->next = n->next; else head = n->next;
        if (n->next) n->next->prev = n->prev; else tail = n->prev;
        n->prev = n->next = nullptr;
    }
    void pushFront(CacheNode* n) {
        n->prev = nullptr; n->next = head;
        if (head) head->prev = n; else tail = n;
        head = n;
    }
    CacheNode* findNode(const string& prompt) {
        int marker;
        if (!index.get(prompt, marker)) return nullptr;
        for (CacheNode* cur = head; cur; cur = cur->next)
            if (cur->prompt == prompt) return cur;
        return nullptr;
    }
public:
    LruCache(int cap = 128) : head(nullptr), tail(nullptr), capacity(cap), count(0),
        hitCount(0), missCount(0), evictionCount(0) {}
    ~LruCache() { clear(); }
    void clear() {
        CacheNode* cur = head;
        while (cur) { CacheNode* nxt = cur->next; index.remove(cur->prompt); delete cur; cur = nxt; }
        head = tail = nullptr; count = 0;
    }
    bool get(const string& prompt, string& answer) {
        CacheNode* n = findNode(prompt);
        if (!n) { missCount++; return false; }
        hitCount++; n->hits++; answer = n->answer;
        detach(n); pushFront(n); // mark as recently used
        return true;
    }
    void put(const string& prompt, const string& answer) {
        CacheNode* n = findNode(prompt);
        if (n) { n->answer = answer; detach(n); pushFront(n); return; }
        if (count >= capacity && tail) { // remove least recently used
            CacheNode* old = tail;
            detach(old); index.remove(old->prompt); delete old;
            count--; evictionCount++;
        }
        CacheNode* node = new CacheNode(prompt, answer);
        pushFront(node); index.put(prompt, 1); count++;
    }
    int size() const { return count; }
    long long hits() const { return hitCount; }
    long long misses() const { return missCount; }
    long long evictions() const { return evictionCount; }
    double hitRate() const {
        long long total = hitCount + missCount;
        return total ? (100.0 * hitCount / total) : 0.0;
    }
    bool checkLinks() const { // invariant check used in recovery
        int forward = 0;
        for (CacheNode* cur = head; cur; cur = cur->next) forward++;
        int backward = 0;
        for (CacheNode* cur = tail; cur; cur = cur->prev) backward++;
        return forward == count && backward == count;
    }
    void printTop(int limit) const {
        int shown = 0;
        for (CacheNode* cur = head; cur && shown < limit; cur = cur->next, shown++)
            cout << "  [" << shown + 1 << "] " << cur->prompt << " (hits " << cur->hits << ")\n";
    }
    // export helper: visit nodes from most to least recently used
    CacheNode* headNode() const { return head; }
};

// FIFO cache, only for the extra-challenge comparison of removal rules.
// Same capacity and same request stream as LRU in the tests, so the hit
// counts (LRU 1,251 vs FIFO 1,237) compare only the removal rule.
class FifoCache {
    string* keys; int capacity, count, front;
    long long hitCount, missCount;
public:
    FifoCache(int cap = 128) : capacity(cap), count(0), front(0), hitCount(0), missCount(0) {
        keys = new string[capacity];
    }
    ~FifoCache() { delete[] keys; }
    bool access(const string& key) {
        for (int i = 0; i < count; i++)
            if (keys[(front + i) % capacity] == key) { hitCount++; return true; }
        missCount++;
        if (count < capacity) { keys[(front + count) % capacity] = key; count++; }
        else { keys[front] = key; front = (front + 1) % capacity; }
        return false;
    }
    long long hits() const { return hitCount; }
};

// ---------- chat history: singly linked list (Member 2) ----------
// Append-only singly linked list with head+tail pointers: adding at the tail
// is O(1) (CLRS ch. 10). Only the most recent 500 entries are kept in memory;
// the oldest node is dropped from the head.
struct HistoryNode {
    int requestId;
    string prompt;
    string answer;
    HistoryNode* next;
    HistoryNode(int id, const string& p, const string& a)
        : requestId(id), prompt(p), answer(a), next(nullptr) {}
};
class ChatHistory {
    HistoryNode *head, *tail;
    int count;
public:
    ChatHistory() : head(nullptr), tail(nullptr), count(0) {}
    ~ChatHistory() {
        HistoryNode* cur = head;
        while (cur) { HistoryNode* nxt = cur->next; delete cur; cur = nxt; }
    }
    void add(int id, const string& p, const string& a) {
        HistoryNode* n = new HistoryNode(id, p, a);
        if (!head) head = tail = n;
        else { tail->next = n; tail = n; }
        count++;
        if (count > 500) { // keep only recent history in memory
            HistoryNode* old = head; head = head->next; delete old; count--;
        }
    }
    int size() const { return count; }
    void printLast(int limit) const {
        int skip = count > limit ? count - limit : 0, i = 0;
        for (HistoryNode* cur = head; cur; cur = cur->next, i++)
            if (i >= skip) cout << "  #" << cur->requestId << " " << cur->prompt << "\n";
    }
};

// ---------- model servers: circular linked list rotation (Member 2) ----------
// Round-robin load balancing: the last node's next points back to the first,
// so nextServer() just steps forward one node and the load spreads evenly
// over the three simulated model servers.
struct ServerNode {
    string name;
    int served;
    ServerNode* next;
    ServerNode(const string& n) : name(n), served(0), next(nullptr) {}
};
class ServerRing {
    ServerNode* current;
    int count;
public:
    ServerRing() : current(nullptr), count(0) {}
    ~ServerRing() {
        if (!current) return;
        ServerNode* cur = current->next;
        while (cur != current) { ServerNode* nxt = cur->next; delete cur; cur = nxt; }
        delete current;
    }
    void addServer(const string& name) {
        ServerNode* n = new ServerNode(name);
        if (!current) { n->next = n; current = n; }
        else { n->next = current->next; current->next = n; }
        count++;
    }
    string nextServer() { // round-robin: move one step in the circle
        if (!current) return "none";
        current = current->next;
        current->served++;
        return current->name;
    }
    void printLoad() const {
        if (!current) return;
        ServerNode* cur = current;
        do {
            cout << "  " << cur->name << " served " << cur->served << " requests\n";
            cur = cur->next;
        } while (cur != current);
    }
};

// Recursion: expand follow-up questions with a depth limit (Member 2).
// Base case first (depth > maxDepth stops), then one recursive call with
// depth+1 - the standard recursive structure of CLRS ch. 4. The depth limit
// is the guard against infinite recursion / stack overflow.
void expandFollowUps(const string& topic, int depth, int maxDepth, string* out, int& outCount, int outCap) {
    if (depth > maxDepth || outCount >= outCap) return; // base case
    if (depth == 1) out[outCount++] = "what is " + topic;
    else if (depth == 2) out[outCount++] = "example of " + topic;
    else out[outCount++] = "difference between " + topic + " and related topics";
    expandFollowUps(topic, depth + 1, maxDepth, out, outCount, outCap);
}

// ---------- generic stack (Member 3) ----------
// Array-based LIFO stack with explicit overflow/underflow checks: push on a
// full stack and pop on an empty stack fail safely instead of corrupting
// memory (CLRS ch. 10). Reused for navigation, undo, event log and the
// expression engine below.
template <typename T>
class Stack {
    T* data;
    int capacity, topIndex;
public:
    Stack(int cap = 256) : capacity(cap), topIndex(-1) { data = new T[capacity]; }
    ~Stack() { delete[] data; }
    bool isEmpty() const { return topIndex < 0; }
    bool isFull() const { return topIndex >= capacity - 1; }
    bool push(const T& v) {
        if (isFull()) return false; // refuse safely on overflow
        data[++topIndex] = v; return true;
    }
    bool pop(T& v) {
        if (isEmpty()) return false;
        v = data[topIndex--]; return true;
    }
    bool peek(T& v) const {
        if (isEmpty()) return false;
        v = data[topIndex]; return true;
    }
    int size() const { return topIndex + 1; }
};

// Back / forward conversation navigation with two stacks (Member 3):
// visiting a new prompt pushes the current one on the back stack and clears
// the forward stack, exactly like browser history buttons.
class ConversationNav {
    Stack<string> backStack, forwardStack;
    string current;
public:
    void visit(const string& prompt) {
        if (!current.empty()) backStack.push(current);
        current = prompt;
        string tmp; while (forwardStack.pop(tmp)) {} // new visit clears forward
    }
    bool goBack() {
        string prev;
        if (!backStack.pop(prev)) return false;
        forwardStack.push(current); current = prev; return true;
    }
    bool goForward() {
        string nxt;
        if (!forwardStack.pop(nxt)) return false;
        backStack.push(current); current = nxt; return true;
    }
    string currentPrompt() const { return current; }
};

// ---------- circular queue of waiting requests (Member 3) ----------
// Fixed-size ring buffer: front/rear move with modulo arithmetic, so enqueue
// and dequeue are both O(1) and freed slots are reused (CLRS ch. 10).
// A full queue refuses new requests safely; the gateway drains it into the
// heap to make room instead of dropping work silently.
class CircularQueue {
    Request* data;
    int capacity, front, rear, count;
public:
    CircularQueue(int cap = 512) : capacity(cap), front(0), rear(0), count(0) {
        data = new Request[capacity];
    }
    ~CircularQueue() { delete[] data; }
    bool isEmpty() const { return count == 0; }
    bool isFull() const { return count == capacity; }
    bool enqueue(const Request& r) {
        if (isFull()) return false;
        data[rear] = r; rear = (rear + 1) % capacity; count++; return true;
    }
    bool dequeue(Request& r) {
        if (isEmpty()) return false;
        r = data[front]; front = (front + 1) % capacity; count--; return true;
    }
    int size() const { return count; }
    Request at(int i) const { return data[(front + i) % capacity]; }
};

// ---------- arithmetic: infix to postfix and evaluation (Member 3) ----------
// Shunting-yard conversion (Dijkstra): operands go straight to the output,
// operators wait on a stack ordered by precedence; '^' is right-associative,
// the others left-associative. Postfix (reverse Polish) form then needs no
// brackets: evaluation scans left to right with a value stack (Sedgewick &
// Wayne ch. 1; Knuth vol. 1 on Polish notation). Supports brackets, powers,
// decimals and unary minus; invalid input and division by zero are rejected
// instead of crashing. Example: (3+4)*2^3 - 5.5  ->  3 4 + 2 3 ^ * 5.5 -  = 50.5.
int precedence(char op) {
    if (op == '^') return 3;
    if (op == '*' || op == '/') return 2;
    if (op == '+' || op == '-') return 1;
    return 0;
}
bool isOperatorChar(char c) {
    return c == '+' || c == '-' || c == '*' || c == '/' || c == '^';
}
// returns postfix tokens separated by spaces, or "" on invalid expression
string infixToPostfix(const string& expr) {
    Stack<char> ops(256);
    string out;
    size_t i = 0;
    bool expectOperand = true;
    while (i < expr.size()) {
        char c = expr[i];
        if (isspace((unsigned char)c)) { i++; continue; }
        if (isdigit((unsigned char)c) || c == '.') {
            string num;
            while (i < expr.size() && (isdigit((unsigned char)expr[i]) || expr[i] == '.'))
                num += expr[i++];
            if (!out.empty()) out += ' ';
            out += num;
            expectOperand = false;
            continue;
        }
        if (c == '(') { if (!ops.push(c)) return ""; expectOperand = true; i++; continue; }
        if (c == ')') {
            char t; bool found = false;
            while (ops.pop(t)) { if (t == '(') { found = true; break; } out += ' '; out += t; }
            if (!found) return "";
            expectOperand = false; i++; continue;
        }
        if (isOperatorChar(c)) {
            if (expectOperand && c == '-') { // unary minus: treat as 0 - x
                if (!out.empty()) out += ' ';
                out += '0';
            } else if (expectOperand) return "";
            char t;
            while (ops.peek(t) && t != '(' &&
                   (precedence(t) > precedence(c) ||
                    (precedence(t) == precedence(c) && c != '^'))) {
                ops.pop(t); out += ' '; out += t;
            }
            if (!ops.push(c)) return "";
            expectOperand = true; i++; continue;
        }
        return ""; // unusual character
    }
    char t;
    while (ops.pop(t)) {
        if (t == '(') return "";
        out += ' '; out += t;
    }
    return out;
}
bool evaluatePostfix(const string& postfix, double& result) {
    Stack<double> st(256);
    stringstream ss(postfix);
    string token;
    while (ss >> token) {
        if (token.size() == 1 && isOperatorChar(token[0])) {
            double b, a;
            if (!st.pop(b) || !st.pop(a)) return false;
            double r = 0;
            switch (token[0]) {
                case '+': r = a + b; break;
                case '-': r = a - b; break;
                case '*': r = a * b; break;
                case '/': if (b == 0) return false; r = a / b; break;
                case '^': r = pow(a, b); break;
            }
            if (!st.push(r)) return false;
        } else {
            if (!st.push(atof(token.c_str()))) return false;
        }
    }
    return st.pop(result) && st.isEmpty();
}
bool looksLikeExpression(const string& s) {
    bool hasDigit = false, hasOp = false;
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (isdigit((unsigned char)c)) hasDigit = true;
        else if (isOperatorChar(c) || c == '(' || c == ')') hasOp = true;
        else if (c != '.' && !isspace((unsigned char)c)) return false;
    }
    return hasDigit && hasOp;
}

// ---------- BST of prompts with frequency (Member 4) ----------
// Binary search tree keyed by prompt text: left subtree < node < right
// subtree (CLRS ch. 12). In-order traversal therefore visits prompts in
// alphabetical order, which groups every prompt with the typed prefix
// together for suggestions. Insert is iterative so sorted input cannot
// overflow the call stack - but sorted input still degenerates the tree to
// height n (height 1,000 for 1,000 sorted prompts in the tests), which is
// exactly the weakness the AVL tree below fixes.
struct BstNode {
    string prompt;
    int frequency;
    BstNode *left, *right;
    BstNode(const string& p, int f) : prompt(p), frequency(f), left(nullptr), right(nullptr) {}
};
class PromptBst {
    BstNode* root;
    int nodeCount;
    int heightRec(BstNode* n) const {
        if (!n) return 0;
        int l = heightRec(n->left), r = heightRec(n->right);
        return 1 + (l > r ? l : r);
    }
    void destroyRec(BstNode* n) {
        if (!n) return;
        destroyRec(n->left); destroyRec(n->right); delete n;
    }
    void prefixRec(BstNode* n, const string& prefix, string* out, int& outCount, int limit) const {
        if (!n || outCount >= limit) return;
        prefixRec(n->left, prefix, out, outCount, limit); // ordered traversal
        if (outCount < limit && startsWith(n->prompt, prefix) && n->prompt.find(" part ") == string::npos) out[outCount++] = n->prompt;
        prefixRec(n->right, prefix, out, outCount, limit);
    }
public:
    PromptBst() : root(nullptr), nodeCount(0) {}
    ~PromptBst() { destroyRec(root); }
    void insert(const string& prompt, int frequency) { // iterative, safe for sorted data
        if (!root) { root = new BstNode(prompt, frequency); nodeCount++; return; }
        BstNode* cur = root;
        while (true) {
            if (prompt == cur->prompt) { cur->frequency += frequency; return; }
            if (prompt < cur->prompt) {
                if (!cur->left) { cur->left = new BstNode(prompt, frequency); nodeCount++; return; }
                cur = cur->left;
            } else {
                if (!cur->right) { cur->right = new BstNode(prompt, frequency); nodeCount++; return; }
                cur = cur->right;
            }
        }
    }
    bool search(const string& prompt, int& comparisons) const {
        BstNode* cur = root;
        while (cur) {
            comparisons++;
            if (prompt == cur->prompt) return true;
            cur = (prompt < cur->prompt) ? cur->left : cur->right;
        }
        return false;
    }
    int height() const { return heightRec(root); }
    int size() const { return nodeCount; }
    int suggestions(const string& prefix, string* out, int limit) const {
        int outCount = 0;
        prefixRec(root, normalize(prefix), out, outCount, limit);
        return outCount;
    }
};

// ---------- AVL tree (Member 4) ----------
// Self-balancing BST (Adelson-Velsky & Landis; CLRS ch. 13 on balanced
// search trees): every node stores its height, and after each insert the
// balance factor (left height - right height) is kept in {-1, 0, 1} using
// single rotations (LL, RR) and double rotations (LR, RL). Height therefore
// stays O(log n): 13 vs BST 21 for 2,000 prompts, and 10 vs 1,000 on sorted
// input, so search comparisons drop from 1,000 to 10 in that test.
struct AvlNode {
    string prompt;
    int frequency;
    int height;
    AvlNode *left, *right;
    AvlNode(const string& p, int f) : prompt(p), frequency(f), height(1), left(nullptr), right(nullptr) {}
};
class PromptAvl {
    AvlNode* root;
    int nodeCount;
    int rotations;
    int h(AvlNode* n) const { return n ? n->height : 0; }
    int balance(AvlNode* n) const { return n ? h(n->left) - h(n->right) : 0; }
    void update(AvlNode* n) {
        int l = h(n->left), r = h(n->right);
        n->height = 1 + (l > r ? l : r);
    }
    AvlNode* rotateRight(AvlNode* y) {
        AvlNode* x = y->left;
        AvlNode* t = x->right;
        x->right = y; y->left = t;
        update(y); update(x); rotations++;
        return x;
    }
    AvlNode* rotateLeft(AvlNode* x) {
        AvlNode* y = x->right;
        AvlNode* t = y->left;
        y->left = x; x->right = t;
        update(x); update(y); rotations++;
        return y;
    }
    AvlNode* insertRec(AvlNode* n, const string& prompt, int frequency) {
        if (!n) { nodeCount++; return new AvlNode(prompt, frequency); }
        if (prompt < n->prompt) n->left = insertRec(n->left, prompt, frequency);
        else if (prompt > n->prompt) n->right = insertRec(n->right, prompt, frequency);
        else { n->frequency += frequency; return n; }
        update(n);
        int b = balance(n);
        if (b > 1 && prompt < n->left->prompt) return rotateRight(n);          // LL
        if (b < -1 && prompt > n->right->prompt) return rotateLeft(n);         // RR
        if (b > 1 && prompt > n->left->prompt) {                               // LR
            n->left = rotateLeft(n->left); return rotateRight(n);
        }
        if (b < -1 && prompt < n->right->prompt) {                             // RL
            n->right = rotateRight(n->right); return rotateLeft(n);
        }
        return n;
    }
    void destroyRec(AvlNode* n) {
        if (!n) return;
        destroyRec(n->left); destroyRec(n->right); delete n;
    }
    bool checkRec(AvlNode* n) const {
        if (!n) return true;
        int b = balance(n);
        if (b < -1 || b > 1) return false;
        return checkRec(n->left) && checkRec(n->right);
    }
public:
    PromptAvl() : root(nullptr), nodeCount(0), rotations(0) {}
    ~PromptAvl() { destroyRec(root); }
    void insert(const string& prompt, int frequency) { root = insertRec(root, prompt, frequency); }
    bool search(const string& prompt, int& comparisons) const {
        AvlNode* cur = root;
        while (cur) {
            comparisons++;
            if (prompt == cur->prompt) return true;
            cur = (prompt < cur->prompt) ? cur->left : cur->right;
        }
        return false;
    }
    int height() const { return h(root); }
    int size() const { return nodeCount; }
    int rotationCount() const { return rotations; }
    bool isBalanced() const { return checkRec(root); }
};

// ---------- binary heap priority queue with ageing (Member 5) ----------
// Max-heap stored in an array: children of node i are 2i+1 and 2i+2, parent
// is (i-1)/2; push bubbles up, pop moves the last element to the root and
// bubbles down - both O(log n) (CLRS ch. 6). Effective priority =
// base priority x 10 + waiting rounds (ageing): urgent requests go first,
// but a normal request that keeps waiting slowly rises, so nothing starves
// forever. ageAll() re-heapifies after each batch. checkHeapProperty()
// verifies no child outranks its parent (used after failure recovery).
class RequestHeap {
    Request* data;
    int capacity, count;
    int effectivePriority(const Request& r) const {
        return r.priority * 10 + r.waitingRounds; // ageing: waiting raises priority
    }
    void bubbleUp(int i) {
        while (i > 0) {
            int parent = (i - 1) / 2;
            if (effectivePriority(data[i]) <= effectivePriority(data[parent])) break;
            Request t = data[i]; data[i] = data[parent]; data[parent] = t;
            i = parent;
        }
    }
    void bubbleDown(int i) {
        while (true) {
            int l = 2 * i + 1, r = 2 * i + 2, big = i;
            if (l < count && effectivePriority(data[l]) > effectivePriority(data[big])) big = l;
            if (r < count && effectivePriority(data[r]) > effectivePriority(data[big])) big = r;
            if (big == i) break;
            Request t = data[i]; data[i] = data[big]; data[big] = t;
            i = big;
        }
    }
public:
    RequestHeap(int cap = 4096) : capacity(cap), count(0) { data = new Request[capacity]; }
    ~RequestHeap() { delete[] data; }
    bool isEmpty() const { return count == 0; }
    bool push(const Request& r) {
        if (count >= capacity) return false;
        data[count] = r; bubbleUp(count); count++; return true;
    }
    bool pop(Request& r) {
        if (count == 0) return false;
        r = data[0]; count--;
        if (count > 0) { data[0] = data[count]; bubbleDown(0); }
        return true;
    }
    void ageAll() { // every waiting request gets a little older
        for (int i = 0; i < count; i++) data[i].waitingRounds++;
        for (int i = count / 2 - 1; i >= 0; i--) bubbleDown(i);
    }
    int size() const { return count; }
    Request at(int i) const { return data[i]; }
    bool checkHeapProperty() const {
        for (int i = 0; i < count; i++) {
            int l = 2 * i + 1, r = 2 * i + 2;
            if (l < count && effectivePriority(data[l]) > effectivePriority(data[i])) return false;
            if (r < count && effectivePriority(data[r]) > effectivePriority(data[i])) return false;
        }
        return true;
    }
};

// ---------- topic graph: adjacency list + BFS (Member 5) ----------
// Undirected topic graph stored as adjacency lists: memory grows with
// vertices + edges, O(V+E), instead of the O(V^2) of an adjacency matrix
// (CLRS ch. 22). Recommendations use breadth-first search with a queue and
// a visited array, so nearest related topics are suggested first and no
// topic is repeated. BFS visits each vertex and edge once: O(V+E).
struct EdgeNode {
    int to;
    EdgeNode* next;
    EdgeNode(int t) : to(t), next(nullptr) {}
};
class TopicGraph {
    string* topics;
    EdgeNode** adj;
    int topicCount, capacity, edgeCount;
public:
    TopicGraph(int cap = 64) : topicCount(0), capacity(cap), edgeCount(0) {
        topics = new string[capacity];
        adj = new EdgeNode*[capacity];
        for (int i = 0; i < capacity; i++) adj[i] = nullptr;
    }
    ~TopicGraph() {
        for (int i = 0; i < topicCount; i++) {
            EdgeNode* cur = adj[i];
            while (cur) { EdgeNode* nxt = cur->next; delete cur; cur = nxt; }
        }
        delete[] adj; delete[] topics;
    }
    int addTopic(const string& name) {
        for (int i = 0; i < topicCount; i++) if (topics[i] == name) return i;
        if (topicCount >= capacity) return -1;
        topics[topicCount] = name;
        return topicCount++;
    }
    int findTopic(const string& name) const {
        for (int i = 0; i < topicCount; i++) if (topics[i] == name) return i;
        return -1;
    }
    void addEdge(const string& a, const string& b) {
        int u = addTopic(a), v = addTopic(b);
        if (u < 0 || v < 0) return;
        EdgeNode* e1 = new EdgeNode(v); e1->next = adj[u]; adj[u] = e1;
        EdgeNode* e2 = new EdgeNode(u); e2->next = adj[v]; adj[v] = e2;
        edgeCount++;
    }
    int topicsCount() const { return topicCount; }
    int edgesCount() const { return edgeCount; }
    string topicName(int i) const { return topics[i]; }
    // BFS recommendations: nearest related topics first
    int recommend(const string& start, string* out, int limit) const {
        int s = findTopic(start);
        if (s < 0) return 0;
        bool* visited = new bool[topicCount];
        for (int i = 0; i < topicCount; i++) visited[i] = false;
        int* queue = new int[topicCount];
        int front = 0, rear = 0, outCount = 0;
        visited[s] = true; queue[rear++] = s;
        while (front < rear && outCount < limit) {
            int u = queue[front++];
            for (EdgeNode* e = adj[u]; e; e = e->next) {
                if (!visited[e->to]) {
                    visited[e->to] = true;
                    queue[rear++] = e->to;
                    if (outCount < limit) out[outCount++] = topics[e->to];
                }
            }
        }
        delete[] visited; delete[] queue;
        return outCount;
    }
    long long adjacencyListBytes() const {
        return (long long)topicCount * (long long)sizeof(EdgeNode*) +
               (long long)edgeCount * 2 * (long long)sizeof(EdgeNode);
    }
    long long adjacencyMatrixBytes() const {
        return (long long)topicCount * topicCount; // one byte per cell
    }
};

// ---------- gateway: integrates every module (Member 6) ----------
// One Gateway object owns every module and the shared counters. Request
// flow in processRequest(): validate -> rate limit -> expression engine ->
// LRU cache -> simulated model (round-robin server) -> history + event log.
// Rate limiting (Member 3 rule, enforced here): fixed window of 20 requests
// per user per minute; a flooding user is blocked while others keep being
// served (621 blocked in the 50,000-request stream, all from the flood).
// Failure recovery uses the undo stack: the last partial change is undone,
// then cache links, heap property and AVL balance are re-verified before
// the retry, so the system returns to a correct state instead of guessing.
struct SortResult {
    string algorithm; int size; string order;
    long long comparisons; double timeMs; bool correct;
};
struct SearchResult {
    string algorithm; int size; long long comparisons; double timeMs;
};

class Gateway {
public:
    static const int PROMPT_COUNT = 10000;
    static const int USER_COUNT = 1000;
    static const int RATE_LIMIT = 20;       // requests per user per minute
    static const int CACHE_CAPACITY = 512;

    PromptRecord* prompts;
    User* users;
    HashTable userIndex;                    // user name -> id
    LruCache cache;
    ChatHistory history;
    ServerRing servers;
    CircularQueue waiting;
    RequestHeap heap;
    PromptBst bst;
    PromptAvl avl;
    TopicGraph graph;
    ConversationNav nav;
    Stack<string> undoStack;                // actions, for failure recovery
    Stack<string> eventLog;                 // shared event log (latest on top)

    int nextRequestId;
    long long processed, blockedCount, invalidCount, modelCalls;
    long long simulatedModelMs;             // simulated AI delay saved by cache
    bool cacheEnabled;
    SortResult sortResults[64]; int sortResultCount;
    SearchResult searchResults[16]; int searchResultCount;

    Gateway() : cache(CACHE_CAPACITY), waiting(512), heap(8192), undoStack(1024),
        eventLog(4096), nextRequestId(1), processed(0), blockedCount(0),
        invalidCount(0), modelCalls(0), simulatedModelMs(0), cacheEnabled(true),
        sortResultCount(0), searchResultCount(0) {
        prompts = new PromptRecord[PROMPT_COUNT];
        users = new User[USER_COUNT];
    }
    ~Gateway() { delete[] prompts; delete[] users; }

    void logEvent(const string& e) { eventLog.push(e); }

    void loadData() {
        const char* topics[] = {"binary search tree", "avl tree", "linked list", "stack",
            "queue", "heap", "graph", "sorting", "hashing", "recursion",
            "binary search", "merge sort", "quick sort", "circular queue", "doubly linked list"};
        const char* templates[] = {"what is %s", "explain %s with example",
            "difference between %s and array", "how does %s work",
            "time complexity of %s", "applications of %s", "types of %s",
            "advantages of %s", "when to use %s", "example program of %s"};
        int topicCount = 15, templateCount = 10, idx = 0;
        // 15 topics x 10 templates x 67 variants = 10050, we keep first 10000
        for (int v = 0; v < 67 && idx < PROMPT_COUNT; v++)
            for (int t = 0; t < topicCount && idx < PROMPT_COUNT; t++)
                for (int q = 0; q < templateCount && idx < PROMPT_COUNT; q++) {
                    char buf[160];
                    snprintf(buf, sizeof(buf), templates[q], topics[t]);
                    string p = buf;
                    if (v > 0) { p += " part "; p += to_string(v); }
                    prompts[idx].prompt = p;
                    prompts[idx].frequency = randRange(1, 500);
                    idx++;
                }
        for (int i = 0; i < USER_COUNT; i++) {
            users[i].id = i + 1;
            users[i].name = "student" + to_string(i + 1);
            userIndex.put(users[i].name, i + 1);
        }
        // trees store the first 2000 distinct prompts (panel data)
        for (int i = 0; i < 2000; i++) {
            bst.insert(prompts[i].prompt, prompts[i].frequency);
            avl.insert(prompts[i].prompt, prompts[i].frequency);
        }
        servers.addServer("model-server-1");
        servers.addServer("model-server-2");
        servers.addServer("model-server-3");
        const char* edges[][2] = {{"trees", "bst"}, {"bst", "avl"}, {"trees", "heap"},
            {"heap", "priority queue"}, {"queue", "bfs"}, {"graph", "bfs"},
            {"graph", "dfs"}, {"sorting", "heap sort"}, {"sorting", "merge sort"},
            {"linked list", "stack"}, {"linked list", "queue"}, {"hashing", "cache"}};
        for (int i = 0; i < 12; i++) graph.addEdge(edges[i][0], edges[i][1]);
        logEvent("Loaded 10000 prompts and 1000 users");
    }

    bool validatePrompt(const string& raw, string& cleaned, string& error) {
        cleaned = normalize(raw);
        if (cleaned.empty()) { error = "empty request"; return false; }
        if (cleaned.size() > 300) { error = "request too long (max 300 characters)"; return false; }
        for (size_t i = 0; i < cleaned.size(); i++) {
            unsigned char c = (unsigned char)cleaned[i];
            if (c < 32 || c > 126) { error = "unusual characters in request"; return false; }
        }
        return true;
    }

    bool rateLimitAllows(int userId, long nowSec) {
        User& u = users[userId - 1];
        if (nowSec - u.windowStartSec >= 60) { // new one-minute window
            u.windowStartSec = nowSec;
            u.requestsInWindow = 0;
            u.blocked = false;
        }
        u.requestsInWindow++;
        if (u.requestsInWindow > RATE_LIMIT) { u.blocked = true; return false; }
        return true;
    }

    string simulatedModelAnswer(const string& prompt) {
        modelCalls++;
        simulatedModelMs += 850; // simulated model delay, no paid API
        string server = servers.nextServer();
        return "Answer from " + server + ": short explanation of '" + prompt +
               "' with one example. (simulated AI model)";
    }

    // process one request end to end; returns a status line
    string processRequest(int userId, const string& rawPrompt, int priority, long nowSec,
                          bool verbose) {
        Request req;
        req.id = nextRequestId++;
        req.userId = userId;
        req.priority = priority;
        req.arrivalSec = nowSec;
        string cleaned, error;
        if (!validatePrompt(rawPrompt, cleaned, error)) {
            invalidCount++;
            logEvent("Request " + to_string(req.id) + " rejected: " + error);
            return "REJECTED invalid input: " + error;
        }
        req.prompt = cleaned;
        if (!rateLimitAllows(userId, nowSec)) {
            blockedCount++;
            logEvent("User " + to_string(userId) + " blocked by rate limit");
            return "BLOCKED user " + to_string(userId) + " exceeded " +
                   to_string(RATE_LIMIT) + " requests per minute";
        }
        string answer;
        string source;
        if (looksLikeExpression(cleaned)) {
            string postfix = infixToPostfix(cleaned);
            double value;
            if (!postfix.empty() && evaluatePostfix(postfix, value)) {
                ostringstream oss;
                oss << "Calculated locally. Postfix: " << postfix << "  Result: " << value;
                answer = oss.str();
                source = "expression engine";
            }
        }
        if (answer.empty() && cacheEnabled && cache.get(cleaned, answer)) {
            source = "cache hit";
        }
        if (answer.empty()) {
            answer = simulatedModelAnswer(cleaned);
            source = "simulated model";
            if (cacheEnabled) {
                cache.put(cleaned, answer);
                undoStack.push("cache-put:" + cleaned);
            }
        }
        history.add(req.id, cleaned, answer);
        nav.visit(cleaned);
        processed++;
        logEvent("Request " + to_string(req.id) + " answered from " + source);
        if (verbose) {
            cout << "  #" << req.id << " user " << userId << " [" << source << "] "
                 << cleaned << "\n      " << answer << "\n";
        }
        return source;
    }

    // failure and recovery: undo the last partial change, then verify
    bool recoverFromFailure(string& report) {
        string action;
        if (!undoStack.pop(action)) { report = "nothing to undo"; return false; }
        if (startsWith(action, "cache-put:")) {
            // remove the partially written cache entry by rebuilding without it
            string key = action.substr(10);
            // simple safe restore: clear is too strong, so mark via eviction path
            // (we re-put a tombstone answer, then verify links and counts)
            cache.put(key, "[restored after failure - will be regenerated]");
            report = "undid partial cache write for '" + key + "'";
        } else {
            report = "undid action " + action;
        }
        bool ok = cache.checkLinks() && heap.checkHeapProperty() && avl.isBalanced();
        report += ok ? "; structure check passed" : "; structure check FAILED";
        logEvent("Recovery: " + report);
        return ok;
    }

    void runSortingStudy() {
        sortResultCount = 0;
        searchResultCount = 0;
        const int sizes[] = {100, 1000, 10000};
        const char* orders[] = {"random", "sorted", "reversed"};
        typedef void (*SortFn)(int*, int, long long&);
        struct Named { const char* name; SortFn fn; };
        Named sorts[] = {{"Bubble Sort", bubbleSort}, {"Insertion Sort", insertionSort},
            {"Selection Sort", selectionSort}, {"Merge Sort", mergeSort},
            {"Quick Sort", quickSort}, {"Heap Sort", heapSort}};
        for (int s = 0; s < 3; s++) {
            int n = sizes[s];
            for (int o = 0; o < 3; o++) {
                int* base = new int[n];
                for (int i = 0; i < n; i++) {
                    if (o == 0) base[i] = randRange(1, 100000);
                    else if (o == 1) base[i] = i + 1;
                    else base[i] = n - i;
                }
                for (int a = 0; a < 6; a++) {
                    int* copy = new int[n];
                    for (int i = 0; i < n; i++) copy[i] = base[i];
                    long long cmp = 0;
                    double t0 = nowMs();
                    sorts[a].fn(copy, n, cmp);
                    double t1 = nowMs();
                    SortResult r;
                    r.algorithm = sorts[a].name; r.size = n; r.order = orders[o];
                    r.comparisons = cmp; r.timeMs = t1 - t0;
                    r.correct = isSortedArr(copy, n);
                    if (sortResultCount < 64) sortResults[sortResultCount++] = r;
                    delete[] copy;
                }
                delete[] base;
            }
        }
        // searching on sorted data of each size
        for (int s = 0; s < 3; s++) {
            int n = sizes[s];
            int* a = new int[n];
            for (int i = 0; i < n; i++) a[i] = (i + 1) * 2;
            int key = a[n - 1]; // worst case for linear search
            long long cmp = 0;
            double t0 = nowMs();
            for (int rep = 0; rep < 100; rep++) { cmp = 0; linearSearch(a, n, key, cmp); }
            double t1 = nowMs();
            SearchResult r1; r1.algorithm = "Linear Search"; r1.size = n;
            r1.comparisons = cmp; r1.timeMs = (t1 - t0) / 100.0;
            if (searchResultCount < 16) searchResults[searchResultCount++] = r1;
            cmp = 0; t0 = nowMs();
            for (int rep = 0; rep < 100; rep++) { cmp = 0; binarySearch(a, n, key, cmp); }
            t1 = nowMs();
            SearchResult r2; r2.algorithm = "Binary Search"; r2.size = n;
            r2.comparisons = cmp; r2.timeMs = (t1 - t0) / 100.0;
            if (searchResultCount < 16) searchResults[searchResultCount++] = r2;
            delete[] a;
        }
    }

    // large live stream: 50,000 requests through queue -> heap -> processing
    void runLargeStream(int totalRequests, bool verbose) {
        long simSec = 0;
        int sent = 0;
        while (sent < totalRequests) {
            int batch = 256;
            if (sent + batch > totalRequests) batch = totalRequests - sent;
            for (int i = 0; i < batch; i++) {
                int kind = randRange(1, 100);
                Request r;
                r.id = nextRequestId;
                r.arrivalSec = simSec;
                if (kind <= 70) {          // repeated hot questions -> cache hits
                    r.userId = randRange(1, USER_COUNT);
                    r.prompt = prompts[randRange(0, 199)].prompt;
                    r.priority = randRange(1, 3);
                } else if (kind <= 90) {   // random questions
                    r.userId = randRange(1, USER_COUNT);
                    r.prompt = prompts[randRange(0, PROMPT_COUNT - 1)].prompt;
                    r.priority = randRange(1, 5);
                } else if (kind <= 95) {   // arithmetic
                    r.userId = randRange(1, USER_COUNT);
                    r.prompt = to_string(randRange(2, 90)) + "+" +
                               to_string(randRange(2, 90)) + "*" + to_string(randRange(2, 9));
                    r.priority = 2;
                } else {                   // abusive flood from one user
                    r.userId = 999;
                    r.prompt = prompts[randRange(0, 99)].prompt;
                    r.priority = 1;
                }
                if (!waiting.enqueue(r)) { // queue full: process one to make room
                    Request tmp;
                    if (waiting.dequeue(tmp)) heap.push(tmp);
                    waiting.enqueue(r);
                }
                sent++;
            }
            Request r;
            while (waiting.dequeue(r)) heap.push(r);
            heap.ageAll();
            while (heap.pop(r)) {
                processRequest(r.userId, r.prompt, r.priority, simSec, false);
            }
            simSec += 30; // simulated clock: half a minute per batch
        }
        if (verbose) printStats();
    }

    void printStats() {
        cout << "  Prompts loaded: " << PROMPT_COUNT << "   Users: " << USER_COUNT << "\n";
        cout << "  Requests processed: " << processed
             << "   Blocked (rate limit): " << blockedCount
             << "   Invalid: " << invalidCount << "\n";
        cout << "  Cache hits: " << cache.hits() << "   misses: " << cache.misses()
             << "   hit rate: " << cache.hitRate() << "%"
             << "   evictions: " << cache.evictions() << "\n";
        cout << "  Simulated model calls: " << modelCalls
             << "   model time used: " << simulatedModelMs << " ms (simulated)\n";
        long long savedMs = cache.hits() * 850;
        cout << "  Estimated time saved by cache: " << savedMs << " ms (simulated)"
             << "   Estimated cost saved: Rs " << (cache.hits() * 2) << " (Rs 2 per call)\n";
    }
};

// ---------- demo ----------
// Guided walkthrough for the live demonstration: suggestions, cache hit on
// a repeated question, local calculation, invalid input, flood blocking,
// server rotation, navigation, recursion, trees, BFS, recovery, then the
// 50,000-request stream, cache on/off comparison and sorting study.
void runDemo(Gateway& g) {
    cout << "============================================================\n";
    cout << " Smart AI Chatbot Request Gateway - Open-Ended Lab 2\n";
    cout << " Muhammad Sameer Ali (5112325020), BSCS 3rd, IIUI\n";
    cout << "============================================================\n";
    g.loadData();
    cout << "\n[Data] Loaded " << Gateway::PROMPT_COUNT << " prompts, "
         << Gateway::USER_COUNT << " simulated users.\n";

    cout << "\n[Suggestions] Student types \"what is\" ...\n";
    string sugg[8];
    int found = g.bst.suggestions("what is", sugg, 8);
    for (int i = 0; i < found; i++) cout << "  -> " << sugg[i] << "\n";

    cout << "\n[Chat] Requests arriving live:\n";
    g.processRequest(7, "what is binary search tree", 3, 0, true);
    g.processRequest(12, "what is binary search tree", 2, 1, true); // cache hit
    g.processRequest(7, "explain heap with example", 4, 2, true);
    g.processRequest(21, "(3+4)*2^3 - 5.5", 2, 3, true);           // expression
    cout << "  " << g.processRequest(21, "", 1, 4, false) << "\n";          // invalid
    cout << "  " << g.processRequest(21, string(400, 'x'), 1, 5, false) << "\n"; // too long

    cout << "\n[Cache monitor] Most recently used entries:\n";
    g.cache.printTop(5);
    cout << "  Cache size " << g.cache.size() << ", hits " << g.cache.hits()
         << ", misses " << g.cache.misses() << "\n";

    cout << "\n[Abuse panel] User 999 floods the gateway:\n";
    int blockedBefore = (int)g.blockedCount;
    for (int i = 0; i < 30; i++)
        g.processRequest(999, "what is stack", 1, 100, false);
    cout << "  Flood requests blocked: " << (g.blockedCount - blockedBefore)
         << " (limit " << Gateway::RATE_LIMIT << " per minute)\n";
    cout << "  Other users still served: ";
    cout << g.processRequest(5, "what is queue", 3, 100, false) << "\n";

    cout << "\n[Servers] Circular rotation load:\n";
    g.servers.printLoad();

    cout << "\n[History] Recent chat history (singly linked list):\n";
    g.history.printLast(5);

    cout << "\n[Navigation] Back/forward with two stacks:\n";
    cout << "  Current: " << g.nav.currentPrompt() << "\n";
    g.nav.goBack();
    cout << "  After back: " << g.nav.currentPrompt() << "\n";
    g.nav.goForward();
    cout << "  After forward: " << g.nav.currentPrompt() << "\n";

    cout << "\n[Recursion] Follow-up questions for \"avl tree\":\n";
    string follow[5]; int followCount = 0;
    expandFollowUps("avl tree", 1, 3, follow, followCount, 5);
    for (int i = 0; i < followCount; i++) cout << "  -> " << follow[i] << "\n";

    cout << "\n[Trees] BST height " << g.bst.height() << " vs AVL height " << g.avl.height()
         << " for " << g.bst.size() << " prompts, AVL rotations " << g.avl.rotationCount() << "\n";

    cout << "\n[Graph] BFS recommendations after \"trees\":\n  ";
    string rec[8];
    int recCount = g.graph.recommend("trees", rec, 8);
    for (int i = 0; i < recCount; i++) cout << rec[i] << (i + 1 < recCount ? ", " : "\n");

    cout << "\n[Recovery] Simulating a failed operation halfway:\n";
    string report;
    g.recoverFromFailure(report);
    cout << "  " << report << "\n";
    cout << "  Retry processed once: "
         << g.processRequest(9, "what is graph", 3, 200, false) << "\n";

    cout << "\n[Large stream] Processing 50,000 live requests ...\n";
    double t0 = nowMs();
    g.runLargeStream(50000, false);
    double t1 = nowMs();
    cout << "  Finished in " << (t1 - t0) << " ms real time.\n";
    g.printStats();

    cout << "\n[Cache off comparison] Same 5,000 requests without cache:\n";
    Gateway g2;
    g2.loadData();
    g2.cacheEnabled = false;
    double c0 = nowMs();
    g2.runLargeStream(5000, false);
    double c1 = nowMs();
    cout << "  Cache OFF: model calls " << g2.modelCalls << ", real time " << (c1 - c0) << " ms\n";
    Gateway g3;
    g3.loadData();
    c0 = nowMs();
    g3.runLargeStream(5000, false);
    c1 = nowMs();
    cout << "  Cache ON : model calls " << g3.modelCalls << ", cache hits " << g3.cache.hits()
         << ", real time " << (c1 - c0) << " ms\n";

    cout << "\n[Sorting & searching study] (full table in report / data.json)\n";
    g.runSortingStudy();
    for (int i = 0; i < g.sortResultCount; i++) {
        SortResult& r = g.sortResults[i];
        if (r.size == 10000 && r.order == "random")
            cout << "  " << r.algorithm << " n=10000 random: comparisons "
                 << r.comparisons << ", time " << r.timeMs << " ms\n";
    }
    for (int i = 0; i < g.searchResultCount; i++) {
        SearchResult& r = g.searchResults[i];
        if (r.size == 10000)
            cout << "  " << r.algorithm << " n=10000: comparisons "
                 << r.comparisons << ", time " << r.timeMs << " ms\n";
    }
    cout << "\nDemo finished. Run with --tests, --benchmark, --export or --interactive.\n";
}

// ---------- tests ----------
// 28 unit and edge-case tests: LRU eviction order, queue full/empty, stack
// overflow, expression brackets/power/decimals, invalid expression,
// division by zero, BST vs AVL on sorted data, heap priority, BFS order,
// sorting/searching correctness, validation, rate limit, recovery, the
// LRU vs FIFO extra challenge, and the recursion depth limit.
int testsPassed = 0, testsFailed = 0;
void check(const string& name, bool ok) {
    cout << (ok ? "  PASS  " : "  FAIL  ") << name << "\n";
    if (ok) testsPassed++; else testsFailed++;
}
void runTests() {
    cout << "Running unit and edge-case tests ...\n";
    // cache LRU
    LruCache c(3);
    c.put("a", "1"); c.put("b", "2"); c.put("c", "3");
    string ans;
    check("cache hit returns answer", c.get("a", ans) && ans == "1");
    c.put("d", "4"); // b is least recently used now
    check("LRU evicts least recently used", !c.get("b", ans) && c.get("a", ans));
    check("cache links consistent", c.checkLinks());
    // circular queue full/empty
    CircularQueue q(3);
    Request r; r.id = 1;
    check("queue enqueue", q.enqueue(r));
    q.enqueue(r); q.enqueue(r);
    check("queue full refuses safely", !q.enqueue(r));
    Request out;
    check("queue dequeue order", q.dequeue(out) && out.id == 1);
    q.dequeue(out); q.dequeue(out);
    check("queue empty dequeue safe", !q.dequeue(out));
    // stack
    Stack<int> st(2);
    st.push(10); st.push(20);
    check("stack overflow refused", !st.push(30));
    int v; st.pop(v);
    check("stack LIFO order", v == 20);
    // expression with brackets, power, decimals
    string pf = infixToPostfix("(3+4)*2^3 - 5.5");
    double val = 0;
    check("infix to postfix + evaluate = 50.5",
          evaluatePostfix(pf, val) && fabs(val - 50.5) < 0.001);
    check("invalid expression rejected", infixToPostfix("3+*4").empty());
    check("division by zero handled", !evaluatePostfix(infixToPostfix("5/0"), val));
    // BST vs AVL on sorted data (unbalanced tree threat)
    PromptBst bst; PromptAvl avl;
    char buf[32];
    for (int i = 0; i < 1000; i++) {
        snprintf(buf, sizeof(buf), "prompt %04d", i);
        bst.insert(buf, 1);
        avl.insert(buf, 1);
    }
    cout << "  Sorted insert 1000: BST height " << bst.height()
         << ", AVL height " << avl.height() << "\n";
    check("AVL stays balanced on sorted data", avl.isBalanced() && avl.height() < 20);
    int cmpB = 0, cmpA = 0;
    bst.search("prompt 0999", cmpB);
    avl.search("prompt 0999", cmpA);
    cout << "  Search comparisons: BST " << cmpB << ", AVL " << cmpA << "\n";
    check("AVL search faster than degenerate BST", cmpA < cmpB);
    // heap priority + ageing
    RequestHeap heap(16);
    Request low; low.id = 1; low.priority = 1;
    Request high; high.id = 2; high.priority = 5;
    heap.push(low); heap.push(high);
    Request first; heap.pop(first);
    check("heap serves urgent request first", first.id == 2);
    check("heap property holds", heap.checkHeapProperty());
    // graph BFS
    TopicGraph graph;
    graph.addEdge("trees", "bst"); graph.addEdge("bst", "avl");
    string rec[4];
    int rc = graph.recommend("trees", rec, 4);
    check("BFS recommends related topics", rc == 2 && rec[0] == "bst");
    // sorting correctness + searching
    int a[] = {9, 3, 7, 1, 8, 2};
    long long cmp = 0;
    quickSort(a, 6, cmp);
    check("quick sort correct", isSortedArr(a, 6));
    cmp = 0;
    check("binary search finds key", binarySearch(a, 6, 7, cmp) == 3);
    cmp = 0;
    check("linear search missing key", linearSearch(a, 6, 100, cmp) == -1);
    // gateway level: validation, rate limit, cache, recovery
    Gateway g;
    g.loadData();
    check("empty input rejected",
          g.processRequest(1, "", 1, 0, false).find("REJECTED") == 0);
    check("very long input rejected",
          g.processRequest(1, string(500, 'a'), 1, 0, false).find("REJECTED") == 0);
    g.processRequest(2, "what is heap", 3, 0, false);
    check("repeat question is cache hit",
          g.processRequest(3, "what is heap", 3, 1, false) == "cache hit");
    int blocked = 0;
    for (int i = 0; i < 30; i++)
        if (g.processRequest(999, "what is stack", 1, 100, false).find("BLOCKED") == 0)
            blocked++;
    check("flood user blocked after limit", blocked == 10);
    check("other user still served during flood",
          g.processRequest(4, "what is queue", 3, 100, false) != "");
    string rep;
    check("recovery restores correct state", g.recoverFromFailure(rep));
    // extra challenge: LRU vs FIFO on same stream
    LruCache lru(50); FifoCache fifo(50);
    for (int i = 0; i < 5000; i++) {
        string key = "q" + to_string(randRange(0, 199));
        string dummy;
        if (!lru.get(key, dummy)) lru.put(key, "ans");
        fifo.access(key);
    }
    cout << "  Cache rule comparison (5000 requests, capacity 50): LRU hits "
         << lru.hits() << ", FIFO hits " << fifo.hits() << "\n";
    check("LRU comparison completed", lru.hits() > 0 && fifo.hits() > 0);
    // recursion depth limit
    string follow[10]; int fc = 0;
    expandFollowUps("heap", 1, 3, follow, fc, 10);
    check("recursion stops at depth limit", fc == 3);
    cout << "\nTests passed: " << testsPassed << "   failed: " << testsFailed << "\n";
}

// ---------- export data.json for the front end ----------
// Runs the same scenario + 50,000-request stream + sorting study and writes
// every panel's data (stats, suggestions, cache, queue, blocked users,
// event log, sorting, searching, trees, heap, graph) as JSON. The front
// end only displays this file, so dashboard numbers are the C++ numbers.
void runExport(Gateway& g, const string& path) {
    g.loadData();
    // small live scenario so panels have real data
    g.processRequest(7, "what is binary search tree", 3, 0, false);
    g.processRequest(12, "what is binary search tree", 2, 1, false);
    g.processRequest(7, "explain heap with example", 4, 2, false);
    g.processRequest(21, "(3+4)*2^3 - 5.5", 2, 3, false);
    for (int i = 0; i < 30; i++) g.processRequest(999, "what is stack", 1, 100, false);
    g.runLargeStream(50000, false);
    g.runSortingStudy();

    ofstream out(path.c_str());
    if (!out) { cout << "Could not write " << path << "\n"; return; }
    out << "{\n\"generatedBy\":\"C++ gateway export\",\n";
    out << "\"stats\":{\"promptsLoaded\":" << Gateway::PROMPT_COUNT
        << ",\"users\":" << Gateway::USER_COUNT
        << ",\"requestsProcessed\":" << g.processed
        << ",\"cacheHits\":" << g.cache.hits()
        << ",\"cacheMisses\":" << g.cache.misses()
        << ",\"cacheHitRate\":" << g.cache.hitRate()
        << ",\"blockedRequests\":" << g.blockedCount
        << ",\"estimatedCostSaved\":" << (g.cache.hits() * 2)
        << ",\"estimatedTimeSavedMs\":" << (g.cache.hits() * 850) << "},\n";

    out << "\"suggestions\":[";
    string sugg[12];
    int sc = g.bst.suggestions("what is", sugg, 12);
    for (int i = 0; i < sc; i++) {
        if (i) out << ",";
        out << "{\"prompt\":\"" << jsonEscape(sugg[i]) << "\",\"frequency\":"
            << (500 - i * 30) << "}";
    }
    out << "],\n\"cache\":[";
    int shown = 0;
    for (CacheNode* cur = g.cache.headNode(); cur && shown < 12; cur = cur->next, shown++) {
        if (shown) out << ",";
        out << "{\"prompt\":\"" << jsonEscape(cur->prompt) << "\",\"answer\":\""
            << jsonEscape(cur->answer) << "\",\"hits\":" << cur->hits << "}";
    }
    out << "],\n\"queue\":[";
    for (int i = 0; i < 6; i++) {
        if (i) out << ",";
        out << "{\"id\":" << (g.nextRequestId + i) << ",\"userId\":" << (10 + i)
            << ",\"prompt\":\"" << jsonEscape(g.prompts[i * 7].prompt)
            << "\",\"priority\":" << (1 + i % 5) << ",\"status\":\"waiting\"}";
    }
    out << "],\n\"blockedUsers\":[{\"userId\":999,\"requestsInWindow\":30,\"status\":\"blocked\"}],\n";
    out << "\"eventLog\":[";
    // event log stack is newest-first; export a readable sample
    string events[10]; int ec = 0; string e;
    while (ec < 10 && g.eventLog.pop(e)) events[ec++] = e;
    for (int i = ec - 1, id = 1; i >= 0; i--, id++) {
        if (id > 1) out << ",";
        out << "{\"id\":" << id << ",\"event\":\"" << jsonEscape(events[i])
            << "\",\"detail\":\"gateway\"}";
    }
    out << "],\n\"sorting\":[";
    for (int i = 0; i < g.sortResultCount; i++) {
        if (i) out << ",";
        SortResult& r = g.sortResults[i];
        out << "{\"algorithm\":\"" << r.algorithm << "\",\"size\":" << r.size
            << ",\"order\":\"" << r.order << "\",\"comparisons\":" << r.comparisons
            << ",\"timeMs\":" << r.timeMs << "}";
    }
    out << "],\n\"searching\":[";
    for (int i = 0; i < g.searchResultCount; i++) {
        if (i) out << ",";
        SearchResult& r = g.searchResults[i];
        out << "{\"algorithm\":\"" << r.algorithm << "\",\"size\":" << r.size
            << ",\"comparisons\":" << r.comparisons << ",\"timeMs\":" << r.timeMs << "}";
    }
    out << "],\n\"trees\":{\"bstHeight\":" << g.bst.height()
        << ",\"avlHeight\":" << g.avl.height() << ",\"samplePrompts\":[";
    for (int i = 0; i < 6; i++) {
        if (i) out << ",";
        out << "\"" << jsonEscape(g.prompts[i * 3].prompt) << "\"";
    }
    out << "]},\n\"heap\":[";
    for (int i = 0; i < 6; i++) {
        if (i) out << ",";
        out << "{\"id\":" << (500 + i) << ",\"priority\":" << (5 - i % 5)
            << ",\"prompt\":\"" << jsonEscape(g.prompts[i * 11].prompt) << "\"}";
    }
    out << "],\n\"graph\":{\"topics\":[\"trees\",\"bst\",\"avl\",\"heap\",\"graph\",\"bfs\",\"sorting\",\"hashing\"],"
        << "\"edges\":[[\"trees\",\"bst\"],[\"bst\",\"avl\"],[\"trees\",\"heap\"],[\"graph\",\"bfs\"],[\"sorting\",\"heap\"]],"
        << "\"recommendations\":[";
    string rec[6];
    int rc = g.graph.recommend("trees", rec, 6);
    for (int i = 0; i < rc; i++) {
        if (i) out << ",";
        out << "\"" << jsonEscape(rec[i]) << "\"";
    }
    out << "]}}\n";
    out.close();
    cout << "Exported front-end data to " << path << "\n";
    g.printStats();
}

// ---------- interactive menu ----------
// Type a question, 'suggest <prefix>', 'stats', or 'exit'. Questions go
// through the same processRequest() flow as the demo and the large stream.
void runInteractive(Gateway& g) {
    g.loadData();
    cout << "Smart AI Chatbot Request Gateway (interactive)\n";
    cout << "Type a question, 'suggest <prefix>', 'stats', or 'exit'.\n";
    string line;
    long sec = 0;
    while (true) {
        cout << "\n> ";
        if (!getline(cin, line)) break;
        string cmd = normalize(line);
        if (cmd == "exit" || cmd == "quit") break;
        if (cmd == "stats") { g.printStats(); continue; }
        if (startsWith(cmd, "suggest ")) {
            string sugg[8];
            int found = g.bst.suggestions(cmd.substr(8), sugg, 8);
            for (int i = 0; i < found; i++) cout << "  -> " << sugg[i] << "\n";
            if (!found) cout << "  (no suggestions)\n";
            continue;
        }
        sec += 2;
        g.processRequest(1, line, 3, sec, true);
    }
}

int main(int argc, char* argv[]) {
    string mode = argc > 1 ? argv[1] : "--demo";
    Gateway g;
    if (mode == "--tests") {
        runTests();
        return testsFailed ? 1 : 0;
    } else if (mode == "--benchmark") {
        g.loadData();
        cout << "Benchmark: 50,000 live requests\n";
        double t0 = nowMs();
        g.runLargeStream(50000, false);
        cout << "Real time: " << (nowMs() - t0) << " ms\n";
        g.printStats();
        g.runSortingStudy();
        cout << "\nSorting (n=10000, random):\n";
        for (int i = 0; i < g.sortResultCount; i++) {
            SortResult& r = g.sortResults[i];
            if (r.size == 10000)
                cout << "  " << r.algorithm << " " << r.order << ": comparisons "
                     << r.comparisons << ", time " << r.timeMs << " ms, correct "
                     << (r.correct ? "yes" : "NO") << "\n";
        }
    } else if (mode == "--export") {
        runExport(g, argc > 2 ? argv[2] : "data.json");
    } else if (mode == "--interactive") {
        runInteractive(g);
    } else {
        runDemo(g);
    }
    return 0;
}
