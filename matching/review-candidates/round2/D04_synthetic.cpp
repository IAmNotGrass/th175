#ifndef VARIANT
#define VARIANT 0
#endif
struct Node {
    void *object = nullptr;
    Node *previous = nullptr;
    Node *next = nullptr;
    Node *parent = nullptr;
    Node *firstChild = nullptr;
    Node *lastChild = nullptr;
};
struct Labels { int logFormat=0,moduleName=0,invalidFirst=1,invalidLast=2,zombie=3; };
constexpr Labels labels{};
struct Logger {
    int first=0,last=0,children=0;
    constexpr void warn(int,int,int id) { if(id==labels.invalidFirst) ++first; if(id==labels.invalidLast) ++last; }
    constexpr void error(int,int,int id) { if(id==labels.zombie) ++children; }
};
struct GameObjectAPI {
    Node *cursor;
    Logger *logger;
    constexpr int detach(Node*);
    constexpr Node *traversal(Node*);
};
constexpr int GameObjectAPI::detach(Node *node) {
    if (!node)
        return 0x80070057;
    auto next = node->next;
    node->next = nullptr;
    auto prev = node->previous;
    node->previous = nullptr;
    if (node->parent) {
        if (node->parent->firstChild == node) {
            node->parent->firstChild = prev ? prev : next;
            if (prev && logger)
                logger->warn(labels.logFormat, labels.moduleName, labels.invalidFirst);
        }
        if (node->parent->lastChild == node) {
            node->parent->lastChild = next ? next : prev;
            if (next && logger)
                logger->warn(labels.logFormat, labels.moduleName, labels.invalidLast);
        }
        node->parent = nullptr;
    }
    if (cursor == node) {
        if (node->parent) {
#if VARIANT == 1
            struct Step {
                Node *current;
                Node *parent;
            };
            auto step = Step{node->parent, node->parent};
            Node *last = nullptr;
            do {
                cursor = step.current;
                auto previous = step.parent;
                auto p = step.current->parent;
                last = previous;
                step = Step{p, p};
            } while (step.current);
#elif VARIANT == 2
            Node *step = node->parent;
            Node *last = nullptr;
            do {
                step = [&]() {
                    cursor = step;
                    auto previous = step;
                    auto p = step->parent;
                    last = previous;
                    return p;
                }();
            } while (step);
#else
            struct Step {
                Node *current;
                Node *parent;
            };
            auto step = Step{node->parent, node->parent};
            Node *last = nullptr;
            do {
                step = [&]() {
                    cursor = step.current;
                    auto previous = step.parent;
                    auto p = step.current->parent;
                    last = previous;
                    return Step{p, p};
                }();
            } while (step.current);
#endif
            while (last) {
                auto next = last->next;
                last = next;
                if (next)
                    cursor = next;
            }
        } else
            cursor = prev;
    }
    if (next)
        next->previous = prev;
    if (prev)
        prev->next = next;
    if (node->firstChild && logger)
        logger->error(labels.logFormat, labels.moduleName, labels.zombie);
    return 0;
}
constexpr Node *GameObjectAPI::traversal(Node *node) {
    // Test the isolated ancestor/sibling control flow without inventing a way
    // to enter the second parent check after normal unlinking.
#if VARIANT == 1
            struct Step {
                Node *current;
                Node *parent;
            };
            auto step = Step{node->parent, node->parent};
            Node *last = nullptr;
            do {
                cursor = step.current;
                auto previous = step.parent;
                auto p = step.current->parent;
                last = previous;
                step = Step{p, p};
            } while (step.current);
#elif VARIANT == 2
            Node *step = node->parent;
            Node *last = nullptr;
            do {
                step = [&]() {
                    cursor = step;
                    auto previous = step;
                    auto p = step->parent;
                    last = previous;
                    return p;
                }();
            } while (step);
#else
            struct Step {
                Node *current;
                Node *parent;
            };
            auto step = Step{node->parent, node->parent};
            Node *last = nullptr;
            do {
                step = [&]() {
                    cursor = step.current;
                    auto previous = step.parent;
                    auto p = step.current->parent;
                    last = previous;
                    return Step{p, p};
                }();
            } while (step.current);
#endif
            while (last) {
                auto next = last->next;
                last = next;
                if (next)
                    cursor = next;
            }
    return cursor;
}
constexpr bool null_input() { Logger l{}; GameObjectAPI api{nullptr,&l}; return api.detach(nullptr)==static_cast<int>(0x80070057u) && l.first==0 && l.last==0 && l.children==0; }
constexpr bool root_link() { Node prev{},node{},next{}; prev.next=&node; node.previous=&prev; node.next=&next; next.previous=&node; Logger l{}; GameObjectAPI api{&node,&l}; return api.detach(&node)==0 && api.cursor==&prev && !node.previous && !node.next && prev.next==&next && next.previous==&prev && l.first==0 && l.last==0 && l.children==0; }
constexpr bool only_child() { Node parent{},child{}; parent.firstChild=parent.lastChild=&child; child.parent=&parent; Logger l{}; GameObjectAPI api{&child,&l}; return api.detach(&child)==0 && !parent.firstChild && !parent.lastChild && !child.parent && !api.cursor && l.first==0 && l.last==0; }
constexpr bool middle_child() { Node parent{},prev{},child{},next{},unrelated{}; parent.firstChild=&prev; parent.lastChild=&next; prev.next=&child; child.previous=&prev; child.next=&next; next.previous=&child; child.parent=&parent; Logger l{}; GameObjectAPI api{&unrelated,&l}; return api.detach(&child)==0 && parent.firstChild==&prev && parent.lastChild==&next && prev.next==&next && next.previous==&prev && !child.parent && api.cursor==&unrelated; }
constexpr bool warning_child() { Node parent{},prev{},child{},next{},grandchild{}; parent.firstChild=parent.lastChild=&child; child.previous=&prev; child.next=&next; child.parent=&parent; child.firstChild=&grandchild; grandchild.parent=&child; Logger l{}; GameObjectAPI api{&child,&l}; return api.detach(&child)==0 && l.first==1 && l.last==1 && l.children==1 && parent.firstChild==&prev && parent.lastChild==&next && grandchild.parent==&child && api.cursor==&prev; }
constexpr bool ancestor_single() { Node root{},node{}; node.parent=&root; Logger l{}; GameObjectAPI api{&node,&l}; return api.traversal(&node)==&root; }
constexpr bool ancestor_depth() { Node top{},mid{},node{}; mid.parent=&top; node.parent=&mid; Logger l{}; GameObjectAPI api{&node,&l}; return api.traversal(&node)==&top; }
constexpr bool ancestor_siblings() { Node top{},mid{},node{},s1{},s2{}; mid.parent=&top; node.parent=&mid; top.next=&s1; s1.next=&s2; Logger l{}; GameObjectAPI api{&node,&l}; return api.traversal(&node)==&s2; }
static_assert(null_input()); static_assert(root_link()); static_assert(only_child()); static_assert(middle_child()); static_assert(warning_child());
static_assert(ancestor_single()); static_assert(ancestor_depth()); static_assert(ancestor_siblings());