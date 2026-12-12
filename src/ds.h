// ds.h - our own data structures, written by hand so that every operation can be explained in the viva.
#pragma once // stops this header from being pasted twice into one program, which would redefine everything

// ---------------- Dynamic array: a list that grows by itself ----------------
template <typename T> // "template" lets one piece of code work for any element type (int, Location, ...)
class DynArray { // we need lists whose size is unknown until the dataset file is read
    T* data = nullptr; // pointer to the block of memory holding the elements (none yet)
    int count = 0; // how many elements are actually stored
    int room = 0; // how many elements fit before we must get a bigger block
public: // everything below can be used by other code
    DynArray() {} // an empty list costs no memory
    DynArray(const DynArray& other) { *this = other; } // copying must duplicate the elements, so reuse operator=
    DynArray& operator=(const DynArray& other) { // without this, two lists would share (and double free) one block
        if (this == &other) return *this; // assigning a list to itself needs no work
        clear(); // forget our old elements
        for (int i = 0; i < other.count; i++) push(other.data[i]); // copy the other list one element at a time
        return *this; // returning ourselves allows a = b = c
    } // end of assignment operator
    ~DynArray() { delete[] data; } // give the memory back when the list dies, to avoid leaks
    void push(const T& value) { // append at the end: O(1) on average
        if (count == room) { // the block is full, so we need a larger one
            int bigger = room == 0 ? 8 : room * 2; // doubling makes repeated appends cheap on average
            T* fresh = new T[bigger]; // ask for the new block
            for (int i = 0; i < count; i++) fresh[i] = data[i]; // move the existing elements across
            delete[] data; // release the old block
            data = fresh; // start using the new block
            room = bigger; // remember its size
        } // end of growth step
        data[count++] = value; // store the value and increase the element count
    } // end of push
    void removeAt(int index) { // delete one element while keeping the others in order: O(n)
        for (int i = index; i + 1 < count; i++) data[i] = data[i + 1]; // shift later elements one step left
        count--; // the list is now one shorter
    } // end of removeAt
    void pop() { count--; } // drop the last element: O(1)
    void clear() { count = 0; } // empty the list but keep the memory for reuse
    int size() const { return count; } // callers need the length to loop over the list
    T& operator[](int i) { return data[i]; } // lets us write list[i] to read or change an element
    const T& operator[](int i) const { return data[i]; } // same, for lists we promise not to modify
    const T* begin() const { return data; } // first element, which allows "for (x : list)"
    const T* end() const { return data + count; } // one past the last element
}; // end of DynArray

// ---------------- Queue: first in, first out (used by BFS) ----------------
template <typename T> // works for any element type
class Queue { // BFS must visit places in the order they were discovered
    struct Node { T value; Node* next; }; // one link of the chain: the value and a pointer to the link behind it
    Node* head = nullptr; // front of the queue, where we remove
    Node* tail = nullptr; // back of the queue, where we add
public: // usable from outside
    Queue() {} // starts empty
    Queue(const Queue&) = delete; // copying is never needed, so forbid it to prevent double frees
    ~Queue() { while (!empty()) pop(); } // free any links still left
    bool empty() const { return head == nullptr; } // no front link means nothing is waiting
    void push(const T& value) { // join at the back: O(1)
        Node* node = new Node{value, nullptr}; // create the new last link
        if (tail) tail->next = node; else head = node; // hang it behind the old last link, or make it the only one
        tail = node; // it is now the back of the queue
    } // end of push
    T pop() { // leave from the front: O(1); caller must check empty() first
        Node* node = head; // remember the front link so we can delete it
        T value = node->value; // copy out its value
        head = node->next; // the second link becomes the front
        if (!head) tail = nullptr; // if nothing is left, there is no back either
        delete node; // free the removed link
        return value; // hand the value to the caller
    } // end of pop
}; // end of Queue

// ---------------- Stack: last in, first out (route rebuilding and undo) ----------------
template <typename T> // works for any element type
class Stack { // we need "most recent first" behaviour
    struct Node { T value; Node* below; }; // one link: the value and the item underneath it
    Node* head = nullptr; // the top of the stack
public: // usable from outside
    Stack() {} // starts empty
    Stack(const Stack&) = delete; // copying is never needed, so forbid it
    ~Stack() { while (!empty()) pop(); } // free any links still left
    bool empty() const { return head == nullptr; } // nothing on top means empty
    void push(const T& value) { head = new Node{value, head}; } // the new item sits on the old top: O(1)
    T pop() { // remove the newest item: O(1); caller must check empty() first
        Node* node = head; // the link being removed
        T value = node->value; // copy out its value
        head = node->below; // the item underneath becomes the top
        delete node; // free the removed link
        return value; // hand the value back
    } // end of pop
}; // end of Stack

// ---------------- Binary max-heap: always gives the most urgent task first ----------------
struct Task { // what the heap stores: used for incidents and inside Dijkstra
    double key; // priority: bigger goes first (a double so Dijkstra can store distances too)
    int id; // which incident or place this key belongs to
}; // end of Task
class MaxHeap { // a complete binary tree kept inside an array: children of i are at 2i+1 and 2i+2
    DynArray<Task> a; // the array holding the tree level by level
    static bool higher(const Task& x, const Task& y) { // the single rule that decides who goes first
        return x.key > y.key || (x.key == y.key && x.id < y.id); // bigger key wins; on a tie the older id wins
    } // end of higher
    void swapAt(int i, int j) { Task t = a[i]; a[i] = a[j]; a[j] = t; } // exchange two positions
    void siftUp(int i) { // move a new item up until its parent is more urgent: O(log n)
        while (i > 0 && higher(a[i], a[(i - 1) / 2])) { // (i-1)/2 is the parent's position
            swapAt(i, (i - 1) / 2); // child beats parent, so they trade places
            i = (i - 1) / 2; // continue checking from the new position
        } // end of climb
    } // end of siftUp
    void siftDown(int i) { // move an item down until both children are less urgent: O(log n)
        while (true) { // loop until the item has found its place
            int best = i, left = 2 * i + 1, right = 2 * i + 2; // compare the item with its two children
            if (left < a.size() && higher(a[left], a[best])) best = left; // left child is more urgent
            if (right < a.size() && higher(a[right], a[best])) best = right; // right child is more urgent still
            if (best == i) return; // the item already beats both children, so stop
            swapAt(i, best); // pull the more urgent child up
            i = best; // follow our item down
        } // end of descent
    } // end of siftDown
public: // usable from outside
    bool empty() const { return a.size() == 0; } // no tasks waiting
    int size() const { return a.size(); } // number of waiting tasks
    void clear() { a.clear(); } // forget every task, used before rebuilding after undo or load
    void insert(Task t) { a.push(t); siftUp(a.size() - 1); } // add at the bottom, then let it rise
    Task extractMax() { // remove and return the most urgent task: O(log n); caller checks empty() first
        Task top = a[0]; // the root is always the most urgent
        a[0] = a[a.size() - 1]; // move the last item into the hole so the tree stays complete
        a.pop(); // shrink the array
        if (!empty()) siftDown(0); // restore the heap rule from the root
        return top; // hand back the most urgent task
    } // end of extractMax
    bool remove(int id) { // delete a particular task (cancelled or revised): O(n) search + O(log n) repair
        for (int i = 0; i < a.size(); i++) { // a heap is not ordered by id, so we must scan
            if (a[i].id != id) continue; // not the one we want
            a[i] = a[a.size() - 1]; // fill the hole with the last item
            a.pop(); // shrink the array
            if (i < a.size()) { siftUp(i); siftDown(i); } // the moved item may need to go either way
            return true; // report success
        } // end of scan
        return false; // the id was not in the heap
    } // end of remove
}; // end of MaxHeap

// ---------------- AVL tree: a search tree that keeps itself balanced ----------------
struct Rotation { const char* kind; int key; }; // one rebalancing step: which shape, and at which ID
class AVL { // maps a unique ID to a position in an array, with guaranteed O(log n) search, insert and delete
    struct Node { int key, value, height; Node *left, *right; }; // key = ID, value = array position
    Node* root = nullptr; // top of the tree
    int nodes = 0; // how many IDs are stored
    static int h(Node* n) { return n ? n->height : 0; } // an empty subtree has height 0
    static void update(Node* n) { n->height = 1 + (h(n->left) > h(n->right) ? h(n->left) : h(n->right)); } // 1 + taller child
    static Node* rotateRight(Node* y) { // lift the left child up when the left side is too tall
        Node* x = y->left; // x will become the new top of this subtree
        y->left = x->right; // x's right children are bigger than x but smaller than y, so y adopts them
        x->right = y; // y moves down to x's right
        update(y); // y is lower now, so recompute its height first
        update(x); // then x, which depends on y
        return x; // the parent must now point at x
    } // end of rotateRight
    static Node* rotateLeft(Node* x) { // mirror image: lift the right child when the right side is too tall
        Node* y = x->right; // y will become the new top
        x->right = y->left; // x adopts y's smaller children
        y->left = x; // x moves down to y's left
        update(x); // recompute the lower node first
        update(y); // then the new top
        return y; // the parent must now point at y
    } // end of rotateLeft
    void note(const char* kind, int key) { rotations++; if (logging) log.push({kind, key}); } // count, and record if asked
    static void draw(Node* n, int depth, DynArray<Task>& out) { // lists nodes right-to-left so the tree prints sideways
        if (!n) return; // empty subtree
        draw(n->right, depth + 1, out); // bigger IDs are printed higher up
        out.push({(double)depth, n->key}); // remember this node's depth and ID
        draw(n->left, depth + 1, out); // smaller IDs are printed lower down
    } // end of draw
    Node* balance(Node* n) { // called on the way back up after every insert or delete
        update(n); // the subtree may have grown or shrunk
        int diff = h(n->left) - h(n->right); // AVL rule: this difference must be -1, 0 or +1
        if (diff > 1) { // left side too tall
            if (h(n->left->left) < h(n->left->right)) { note("left (first half of Left-Right)", n->left->key); n->left = rotateLeft(n->left); } // Left-Right case
            note("right", n->key); // record the main rotation
            return rotateRight(n); // fix the Left-Left shape
        } // end of left-heavy case
        if (diff < -1) { // right side too tall
            if (h(n->right->right) < h(n->right->left)) { note("right (first half of Right-Left)", n->right->key); n->right = rotateRight(n->right); } // Right-Left case
            note("left", n->key); // record the main rotation
            return rotateLeft(n); // fix the Right-Right shape
        } // end of right-heavy case
        return n; // already balanced
    } // end of balance
    Node* insert(Node* n, int key, int value) { // recursive insert; returns the new top of this subtree
        if (!n) { nodes++; return new Node{key, value, 1, nullptr, nullptr}; } // empty spot found: create the node
        if (key < n->key) n->left = insert(n->left, key, value); // smaller IDs live on the left
        else if (key > n->key) n->right = insert(n->right, key, value); // bigger IDs live on the right
        else n->value = value; // the ID already exists, so only update its position
        return balance(n); // repair heights and balance on the way back up
    } // end of insert
    Node* removeMin(Node* n, Node*& smallest) { // detach the smallest node of a subtree
        if (!n->left) { smallest = n; return n->right; } // no smaller child: this is it; its right child takes its place
        n->left = removeMin(n->left, smallest); // keep going left
        return balance(n); // repair on the way back
    } // end of removeMin
    Node* erase(Node* n, int key) { // recursive delete; returns the new top of this subtree
        if (!n) return nullptr; // ID not found, nothing to do
        if (key < n->key) n->left = erase(n->left, key); // search on the left
        else if (key > n->key) n->right = erase(n->right, key); // search on the right
        else { // this is the node to delete
            Node* l = n->left; // keep its left subtree
            Node* r = n->right; // keep its right subtree
            delete n; // free the node
            nodes--; // one ID fewer
            if (!r) return l; // with no right subtree the left one simply moves up
            Node* successor = nullptr; // will hold the next bigger ID
            r = removeMin(r, successor); // take that ID out of the right subtree
            successor->left = l; // it takes over the left subtree
            successor->right = r; // and the remaining right subtree
            return balance(successor); // rebalance the replacement
        } // end of deletion
        return balance(n); // rebalance ancestors of the deleted node
    } // end of erase
    static void inorder(Node* n, DynArray<int>& out) { // left, self, right visits IDs in ascending order
        if (!n) return; // stop at empty subtrees (the recursion's base case)
        inorder(n->left, out); // all smaller IDs first
        out.push(n->key); // then this ID
        inorder(n->right, out); // then all bigger IDs
    } // end of inorder
    static void destroy(Node* n) { // free the whole tree
        if (!n) return; // nothing here
        destroy(n->left); // free children before the parent
        destroy(n->right); // otherwise we would lose the pointers to them
        delete n; // free this node
    } // end of destroy
public: // usable from outside
    int rotations = 0; // demonstration counter required by the brief
    bool logging = false; // only the demonstration tree records each step
    DynArray<Rotation> log; // the recorded rotations, oldest first
    void shape(DynArray<Task>& out) const { draw(root, 0, out); } // key = depth, id = node ID, for printing
    AVL() {} // starts empty
    AVL(const AVL&) = delete; // copying is never needed, so forbid it
    ~AVL() { destroy(root); } // release all nodes
    void insert(int key, int value) { root = insert(root, key, value); } // public entry point for insertion
    void erase(int key) { root = erase(root, key); } // public entry point for deletion
    int find(int key) const { // search: O(log n); returns the array position, or -1 if absent
        for (Node* n = root; n; n = key < n->key ? n->left : n->right) // walk down, choosing a side each step
            if (n->key == key) return n->value; // found it
        return -1; // fell off the tree, so the ID does not exist
    } // end of find
    void keys(DynArray<int>& out) const { inorder(root, out); } // all IDs in sorted order
    int height() const { return h(root); } // shows the tree stays about log2(n) tall
    int size() const { return nodes; } // number of IDs stored
}; // end of AVL
