// Fragment of discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// ---------------------------------------------------------------- graphs

namespace {

struct Dsu {
    std::vector<int> parent, rank;
    explicit Dsu(int n) : parent(static_cast<std::size_t>(n)), rank(static_cast<std::size_t>(n), 0) {
        std::iota(parent.begin(), parent.end(), 0);
    }
    int find(int x) {
        while (parent[static_cast<std::size_t>(x)] != x) {
            parent[static_cast<std::size_t>(x)] =
                parent[static_cast<std::size_t>(parent[static_cast<std::size_t>(x)])];
            x = parent[static_cast<std::size_t>(x)];
        }
        return x;
    }
    bool unite(int a, int b) {
        a = find(a);
        b = find(b);
        if (a == b) return false;
        if (rank[static_cast<std::size_t>(a)] < rank[static_cast<std::size_t>(b)])
            std::swap(a, b);
        parent[static_cast<std::size_t>(b)] = a;
        if (rank[static_cast<std::size_t>(a)] == rank[static_cast<std::size_t>(b)])
            ++rank[static_cast<std::size_t>(a)];
        return true;
    }
};

struct Tarjan {
    int n;
    const std::vector<std::vector<int>>& adjacency;
    std::vector<int> index, low, stack;
    std::vector<char> onStack;
    int counter{0};
    std::vector<std::vector<int>> components;

    Tarjan(int n_, const std::vector<std::vector<int>>& adj)
        : n(n_), adjacency(adj), index(static_cast<std::size_t>(n_), -1),
          low(static_cast<std::size_t>(n_), 0),
          onStack(static_cast<std::size_t>(n_), 0) {}

    void dfs(int v) {
        index[static_cast<std::size_t>(v)] = low[static_cast<std::size_t>(v)] = counter++;
        stack.push_back(v);
        onStack[static_cast<std::size_t>(v)] = 1;
        for (int w : adjacency[static_cast<std::size_t>(v)]) {
            if (index[static_cast<std::size_t>(w)] < 0) {
                dfs(w);
                low[static_cast<std::size_t>(v)] =
                    std::min(low[static_cast<std::size_t>(v)],
                             low[static_cast<std::size_t>(w)]);
            } else if (onStack[static_cast<std::size_t>(w)]) {
                low[static_cast<std::size_t>(v)] =
                    std::min(low[static_cast<std::size_t>(v)],
                             index[static_cast<std::size_t>(w)]);
            }
        }
        if (low[static_cast<std::size_t>(v)] == index[static_cast<std::size_t>(v)]) {
            std::vector<int> component;
            while (true) {
                const int w = stack.back();
                stack.pop_back();
                onStack[static_cast<std::size_t>(w)] = 0;
                component.push_back(w);
                if (w == v) break;
            }
            std::sort(component.begin(), component.end());
            components.push_back(std::move(component));
        }
    }

    void run() {
        for (int v = 0; v < n; ++v)
            if (index[static_cast<std::size_t>(v)] < 0) dfs(v);
    }
};

void bridgeDfs(int v, int parentEdge, int n,
               const std::vector<std::vector<std::pair<int, int>>>& adjacency,
               std::vector<int>& disc, std::vector<int>& low, int& timer,
               std::vector<std::pair<int, int>>& result) {
    disc[static_cast<std::size_t>(v)] = low[static_cast<std::size_t>(v)] = timer++;
    for (const auto& [to, id] : adjacency[static_cast<std::size_t>(v)]) {
        if (id == parentEdge) continue;
        if (disc[static_cast<std::size_t>(to)] < 0) {
            bridgeDfs(to, id, n, adjacency, disc, low, timer, result);
            low[static_cast<std::size_t>(v)] =
                std::min(low[static_cast<std::size_t>(v)],
                         low[static_cast<std::size_t>(to)]);
            if (low[static_cast<std::size_t>(to)] >
                disc[static_cast<std::size_t>(v)])
                result.push_back({std::min(v, to), std::max(v, to)});
        } else {
            low[static_cast<std::size_t>(v)] =
                std::min(low[static_cast<std::size_t>(v)],
                         disc[static_cast<std::size_t>(to)]);
        }
    }
}

bool bareissDeterminant(std::vector<std::vector<long long>> matrix,
                        long long* determinant) {
    if (!determinant) return false;
    const std::size_t n = matrix.size();
    if (n == 0) {
        *determinant = 1;
        return true;
    }
    long long previous = 1;
    int sign = 1;
    for (std::size_t k = 0; k < n; ++k) {
        std::size_t pivot = k;
        while (pivot < n && matrix[pivot][k] == 0) ++pivot;
        if (pivot == n) {
            *determinant = 0;
            return true;
        }
        if (pivot != k) {
            std::swap(matrix[pivot], matrix[k]);
            sign = -sign;
        }
        const long long pivotValue = matrix[k][k];
        for (std::size_t i = k + 1; i < n; ++i) {
            for (std::size_t j = k + 1; j < n; ++j) {
                long long first = 0, second = 0, numerator = 0;
                if (mulOverflows(matrix[i][j], pivotValue, &first) ||
                    mulOverflows(matrix[i][k], matrix[k][j], &second) ||
                    subOverflows(first, second, &numerator))
                    return false;
                if (previous == 0 || numerator % previous != 0) return false;
                matrix[i][j] = numerator / previous;
            }
            matrix[i][k] = 0;
        }
        previous = pivotValue;
    }
    if (mulOverflows(static_cast<long long>(sign), matrix[n - 1][n - 1],
                     determinant))
        return false;
    return true;
}

} // namespace

bool dijkstraRounds(int n, const std::vector<WeightedEdge>& edges, int source,
                    std::vector<DijkstraRound>* rounds,
                    std::vector<long long>* distance, std::vector<int>* parent) {
    if (rounds) rounds->clear();
    if (!distance || !parent || !graphSizeFits(n) || source < 0 || source >= n)
        return false;
    struct Item { long long dist; int node; };
    struct Greater { bool operator()(const Item& a, const Item& b) const {
        return a.dist > b.dist;
    } };
    std::vector<std::vector<std::pair<int, long long>>> adjacency(
        static_cast<std::size_t>(n));
    for (const auto& e : edges) {
        if (e.from < 0 || e.from >= n || e.to < 0 || e.to >= n || e.weight < 0)
            return false;
        adjacency[static_cast<std::size_t>(e.from)].push_back({e.to, e.weight});
    }
    distance->assign(static_cast<std::size_t>(n),
                     std::numeric_limits<long long>::max());
    parent->assign(static_cast<std::size_t>(n), -1);
    (*distance)[static_cast<std::size_t>(source)] = 0;
    std::priority_queue<Item, std::vector<Item>, Greater> queue;
    queue.push({0, source});
    while (!queue.empty()) {
        const auto [d, v] = queue.top();
        queue.pop();
        if (d != (*distance)[static_cast<std::size_t>(v)]) continue;
        for (const auto& [to, weight] : adjacency[static_cast<std::size_t>(v)]) {
            long long next = 0;
            if (addOverflows(d, weight, &next)) continue;
            if (next >= (*distance)[static_cast<std::size_t>(to)]) continue;
            (*distance)[static_cast<std::size_t>(to)] = next;
            (*parent)[static_cast<std::size_t>(to)] = v;
            queue.push({next, to});
        }
        if (rounds) rounds->push_back({v, *distance});
    }
    return true;
}

bool dijkstra(int n, const std::vector<WeightedEdge>& edges, int source,
              std::vector<long long>* distance, std::vector<int>* parent) {
    return dijkstraRounds(n, edges, source, nullptr, distance, parent);
}

bool bellmanFord(int n, const std::vector<WeightedEdge>& edges, int source,
                 std::vector<long long>* distance, std::vector<int>* parent,
                 bool* negative_cycle) {
    return bellmanFordRounds(n, edges, source, nullptr, distance, parent,
                             negative_cycle);
}

bool bellmanFordRounds(int n, const std::vector<WeightedEdge>& edges,
                       int source, std::vector<BellmanFordRound>* rounds,
                       std::vector<long long>* distance,
                       std::vector<int>* parent, bool* negative_cycle) {
    if (!distance || !parent || !negative_cycle || !graphSizeFits(n) ||
        source < 0 || source >= n)
        return false;
    if (rounds) rounds->clear();
    distance->assign(static_cast<std::size_t>(n),
                     std::numeric_limits<long long>::max());
    parent->assign(static_cast<std::size_t>(n), -1);
    (*distance)[static_cast<std::size_t>(source)] = 0;
    *negative_cycle = false;
    for (int round = 0; round < n - 1; ++round) {
        bool changed = false;
        for (const auto& e : edges) {
            if (e.from < 0 || e.from >= n || e.to < 0 || e.to >= n) return false;
            const long long base = (*distance)[static_cast<std::size_t>(e.from)];
            if (base == std::numeric_limits<long long>::max()) continue;
            long long next = 0;
            if (addOverflows(base, e.weight, &next)) continue;
            if (next < (*distance)[static_cast<std::size_t>(e.to)]) {
                (*distance)[static_cast<std::size_t>(e.to)] = next;
                (*parent)[static_cast<std::size_t>(e.to)] = e.from;
                changed = true;
            }
        }
        if (rounds) rounds->push_back({*distance, changed});
        if (!changed) break;
    }
    for (const auto& e : edges) {
        const long long base = (*distance)[static_cast<std::size_t>(e.from)];
        if (base == std::numeric_limits<long long>::max()) continue;
        long long next = 0;
        if (addOverflows(base, e.weight, &next)) continue;
        if (next < (*distance)[static_cast<std::size_t>(e.to)]) {
            *negative_cycle = true;
            break;
        }
    }
    return true;
}

bool floydWarshall(int n, const std::vector<WeightedEdge>& edges,
                   std::vector<std::vector<long long>>* distance,
                   bool* negative_cycle) {
    if (!distance || !negative_cycle || !graphSizeFits(n)) return false;
    const long long infinity = std::numeric_limits<long long>::max();
    distance->assign(static_cast<std::size_t>(n),
                     std::vector<long long>(static_cast<std::size_t>(n),
                                            infinity));
    for (std::size_t i = 0; i < static_cast<std::size_t>(n); ++i)
        (*distance)[i][i] = 0;
    for (const auto& e : edges) {
        if (e.from < 0 || e.from >= n || e.to < 0 || e.to >= n) return false;
        long long& cell = (*distance)[static_cast<std::size_t>(e.from)]
                                    [static_cast<std::size_t>(e.to)];
        if (e.weight < cell) cell = e.weight;
    }
    // An overflowing path is treated as unreachable; a shorter finite path
    // through another intermediate vertex can still be recorded later.
    for (int k = 0; k < n; ++k) {
        for (int i = 0; i < n; ++i) {
            const long long through =
                (*distance)[static_cast<std::size_t>(i)]
                           [static_cast<std::size_t>(k)];
            if (through == infinity) continue;
            for (int j = 0; j < n; ++j) {
                const long long rest =
                    (*distance)[static_cast<std::size_t>(k)]
                               [static_cast<std::size_t>(j)];
                if (rest == infinity) continue;
                long long candidate = 0;
                if (addOverflows(through, rest, &candidate)) continue;
                long long& cell = (*distance)[static_cast<std::size_t>(i)]
                                            [static_cast<std::size_t>(j)];
                if (candidate < cell) cell = candidate;
            }
        }
    }
    *negative_cycle = false;
    for (int i = 0; i < n; ++i) {
        if ((*distance)[static_cast<std::size_t>(i)]
                       [static_cast<std::size_t>(i)] < 0) {
            *negative_cycle = true;
            break;
        }
    }
    return true;
}

static bool buildTraversalAdjacency(
    int n, const std::vector<std::pair<int, int>>& edges,
    std::vector<std::vector<int>>* adjacency) {
    if (!adjacency || !graphSizeFits(n)) return false;
    adjacency->assign(static_cast<std::size_t>(n), {});
    for (const auto& edge : edges) {
        if (edge.first < 0 || edge.first >= n || edge.second < 0 ||
            edge.second >= n)
            return false;
        (*adjacency)[static_cast<std::size_t>(edge.first)].push_back(edge.second);
    }
    for (auto& row : *adjacency) {
        std::sort(row.begin(), row.end());
        row.erase(std::unique(row.begin(), row.end()), row.end());
    }
    return true;
}

bool breadthFirstTrace(int n, const std::vector<std::pair<int, int>>& edges,
                       int source, TraversalTrace* trace) {
    if (!trace || source < 0 || source >= n) return false;
    std::vector<std::vector<int>> adjacency;
    if (!buildTraversalAdjacency(n, edges, &adjacency)) return false;
    trace->order.clear();
    trace->parent.assign(static_cast<std::size_t>(n), -1);
    trace->frontier.clear();
    std::vector<char> discovered(static_cast<std::size_t>(n), 0);
    std::deque<int> queue;
    queue.push_back(source);
    discovered[static_cast<std::size_t>(source)] = 1;
    while (!queue.empty()) {
        const int vertex = queue.front();
        queue.pop_front();
        trace->order.push_back(vertex);
        for (const int next : adjacency[static_cast<std::size_t>(vertex)]) {
            if (discovered[static_cast<std::size_t>(next)]) continue;
            discovered[static_cast<std::size_t>(next)] = 1;
            trace->parent[static_cast<std::size_t>(next)] = vertex;
            queue.push_back(next);
        }
        trace->frontier.emplace_back(queue.begin(), queue.end());
    }
    return true;
}

bool depthFirstTrace(int n, const std::vector<std::pair<int, int>>& edges,
                     int source, TraversalTrace* trace) {
    if (!trace || source < 0 || source >= n) return false;
    std::vector<std::vector<int>> adjacency;
    if (!buildTraversalAdjacency(n, edges, &adjacency)) return false;
    trace->order.clear();
    trace->parent.assign(static_cast<std::size_t>(n), -1);
    trace->frontier.clear();
    std::vector<char> discovered(static_cast<std::size_t>(n), 0);
    std::vector<int> path;
    std::function<void(int)> visit = [&](int vertex) {
        discovered[static_cast<std::size_t>(vertex)] = 1;
        trace->order.push_back(vertex);
        path.push_back(vertex);
        trace->frontier.push_back(path);
        for (const int next : adjacency[static_cast<std::size_t>(vertex)]) {
            if (discovered[static_cast<std::size_t>(next)]) continue;
            trace->parent[static_cast<std::size_t>(next)] = vertex;
            visit(next);
        }
        path.pop_back();
    };
    visit(source);
    return true;
}

bool depthFirstOrder(int n, const std::vector<std::pair<int, int>>& edges,
                     int first_root, DepthFirstOrder* order) {
    if (!order || !graphSizeFits(n) || first_root < 0 || first_root >= n)
        return false;
    std::vector<std::vector<int>> adjacency(static_cast<std::size_t>(n));
    for (const auto& edge : edges) {
        if (edge.first < 0 || edge.first >= n || edge.second < 0 ||
            edge.second >= n)
            return false;
        adjacency[static_cast<std::size_t>(edge.first)].push_back(edge.second);
    }
    // Sorting keeps the trace deterministic; duplicates stay, because parallel
    // edges are classified separately.
    for (auto& row : adjacency) std::sort(row.begin(), row.end());
    order->discovery.assign(static_cast<std::size_t>(n), 0);
    order->finish.assign(static_cast<std::size_t>(n), 0);
    order->parent.assign(static_cast<std::size_t>(n), -1);
    order->postorder.clear();
    order->classes.clear();
    order->acyclic = true;
    order->topological.clear();
    std::vector<char> colour(static_cast<std::size_t>(n), 0);  // white, gray, black
    int clock = 0;
    std::function<void(int)> visit = [&](int vertex) {
        const std::size_t v = static_cast<std::size_t>(vertex);
        order->discovery[v] = ++clock;
        colour[v] = 1;
        for (const int next : adjacency[v]) {
            const std::size_t u = static_cast<std::size_t>(next);
            if (colour[u] == 0) {
                order->parent[u] = vertex;
                order->classes.push_back({vertex, next, 0});
                visit(next);
            } else if (colour[u] == 1) {
                order->classes.push_back({vertex, next, 1});
                order->acyclic = false;
            } else if (order->discovery[v] < order->discovery[u]) {
                order->classes.push_back({vertex, next, 2});
            } else {
                order->classes.push_back({vertex, next, 3});
            }
        }
        colour[v] = 2;
        order->finish[v] = ++clock;
        order->postorder.push_back(vertex);
    };
    visit(first_root);
    for (int v = 0; v < n; ++v)
        if (colour[static_cast<std::size_t>(v)] == 0) visit(v);
    if (order->acyclic) {
        order->topological.assign(order->postorder.rbegin(),
                                  order->postorder.rend());
    }
    return true;
}

bool kruskalRounds(int n, const std::vector<WeightedEdge>& edges,
                   std::vector<KruskalRound>* rounds,
                   std::vector<WeightedEdge>* mst, long long* total_weight) {
    if (!mst || !total_weight || !graphSizeFits(n)) return false;
    for (const auto& e : edges)
        if (e.from < 0 || e.from >= n || e.to < 0 || e.to >= n) return false;
    std::vector<WeightedEdge> sorted = edges;
    std::sort(sorted.begin(), sorted.end(), [](const WeightedEdge& a,
                                               const WeightedEdge& b) {
        if (a.weight != b.weight) return a.weight < b.weight;
        if (a.from != b.from) return a.from < b.from;
        return a.to < b.to;
    });
    Dsu dsu(n);
    if (rounds) rounds->clear();
    mst->clear();
    long long total = 0;
    for (const auto& e : sorted) {
        const bool accepted = dsu.unite(e.from, e.to);
        if (accepted) {
            mst->push_back(e);
            if (addOverflows(total, e.weight, &total)) return false;
        }
        if (rounds) rounds->push_back({e, accepted, total});
        if (accepted && static_cast<int>(mst->size()) == n - 1) break;
    }
    *total_weight = total;
    return static_cast<int>(mst->size()) == n - 1;
}

bool kruskal(int n, const std::vector<WeightedEdge>& edges,
             std::vector<WeightedEdge>* mst, long long* total_weight) {
    return kruskalRounds(n, edges, nullptr, mst, total_weight);
}

bool prim(int n, const std::vector<WeightedEdge>& edges,
          std::vector<WeightedEdge>* mst, long long* total_weight) {
    if (!mst || !total_weight || !graphSizeFits(n) || n < 1) return false;
    for (const auto& e : edges)
        if (e.from < 0 || e.from >= n || e.to < 0 || e.to >= n) return false;
    mst->clear();
    long long total = 0;
    if (n == 1) {
        *total_weight = 0;
        return true;
    }
    struct Arc {
        int to;
        long long weight;
    };
    std::vector<std::vector<Arc>> adjacency(static_cast<std::size_t>(n));
    for (const auto& e : edges) {
        if (e.from == e.to) continue;
        adjacency[static_cast<std::size_t>(e.from)].push_back({e.to, e.weight});
        adjacency[static_cast<std::size_t>(e.to)].push_back({e.from, e.weight});
    }
    std::vector<bool> used(static_cast<std::size_t>(n), false);
    struct Item {
        long long weight;
        int from;
        int to;
    };
    struct Greater {
        bool operator()(const Item& a, const Item& b) const {
            if (a.weight != b.weight) return a.weight > b.weight;
            if (a.from != b.from) return a.from > b.from;
            return a.to > b.to;
        }
    };
    std::priority_queue<Item, std::vector<Item>, Greater> queue;
    used[0] = true;
    for (const auto& arc : adjacency[0]) queue.push({arc.weight, 0, arc.to});
    while (!queue.empty() && static_cast<int>(mst->size()) < n - 1) {
        const Item item = queue.top();
        queue.pop();
        if (used[static_cast<std::size_t>(item.to)]) continue;
        used[static_cast<std::size_t>(item.to)] = true;
        mst->push_back(WeightedEdge{item.from, item.to, item.weight});
        if (addOverflows(total, item.weight, &total)) return false;
        for (const auto& arc : adjacency[static_cast<std::size_t>(item.to)]) {
            if (!used[static_cast<std::size_t>(arc.to)])
                queue.push({arc.weight, item.to, arc.to});
        }
    }
    *total_weight = total;
    return static_cast<int>(mst->size()) == n - 1;
}

bool edmondsKarp(int n, std::vector<FlowEdge>* edges, int source, int sink,
                 long long* max_flow) {
    if (!edges || !max_flow || !graphSizeFits(n) || source < 0 ||
        source >= n || sink < 0 || sink >= n || source == sink)
        return false;
    for (const auto& e : *edges)
        if (e.from < 0 || e.from >= n || e.to < 0 || e.to >= n ||
            e.capacity < 0)
            return false;

    // One residual arc per original edge (plus a reverse arc) keeps parallel
    // edges apart.  A shared capacity matrix merged them, so the per-edge flow
    // report could add up to more than the total flow.
    struct Arc {
        int to;
        long long residual;
        int reverse;
    };
    const std::size_t none = std::numeric_limits<std::size_t>::max();
    std::vector<std::vector<Arc>> graph(static_cast<std::size_t>(n));
    std::vector<std::size_t> forward(edges->size(), none);
    for (std::size_t i = 0; i < edges->size(); ++i) {
        const FlowEdge& e = (*edges)[i];
        if (e.from == e.to) continue; // a self-loop carries no s-t flow
        const std::size_t from = static_cast<std::size_t>(e.from);
        const std::size_t to = static_cast<std::size_t>(e.to);
        forward[i] = graph[from].size();
        const int back = static_cast<int>(graph[to].size());
        graph[from].push_back({e.to, e.capacity, back});
        graph[to].push_back({e.from, 0, static_cast<int>(forward[i])});
    }

    long long flow = 0;
    std::vector<int> parentVertex(static_cast<std::size_t>(n));
    std::vector<int> parentArc(static_cast<std::size_t>(n));
    while (true) {
        std::fill(parentVertex.begin(), parentVertex.end(), -1);
        parentVertex[static_cast<std::size_t>(source)] = source;
        std::queue<int> queue;
        queue.push(source);
        while (!queue.empty() &&
               parentVertex[static_cast<std::size_t>(sink)] < 0) {
            const int v = queue.front();
            queue.pop();
            const auto& arcs = graph[static_cast<std::size_t>(v)];
            for (std::size_t a = 0; a < arcs.size(); ++a) {
                const Arc& arc = arcs[a];
                if (arc.residual <= 0 ||
                    parentVertex[static_cast<std::size_t>(arc.to)] >= 0)
                    continue;
                parentVertex[static_cast<std::size_t>(arc.to)] = v;
                parentArc[static_cast<std::size_t>(arc.to)] =
                    static_cast<int>(a);
                queue.push(arc.to);
            }
        }
        if (parentVertex[static_cast<std::size_t>(sink)] < 0) break;
        long long pushed = std::numeric_limits<long long>::max();
        for (int v = sink; v != source;) {
            const int u = parentVertex[static_cast<std::size_t>(v)];
            const std::size_t arcIndex =
                static_cast<std::size_t>(parentArc[static_cast<std::size_t>(v)]);
            pushed = std::min(
                pushed,
                graph[static_cast<std::size_t>(u)][arcIndex].residual);
            v = u;
        }
        for (int v = sink; v != source;) {
            const int u = parentVertex[static_cast<std::size_t>(v)];
            Arc& arc = graph[static_cast<std::size_t>(u)]
                            [static_cast<std::size_t>(
                                parentArc[static_cast<std::size_t>(v)])];
            Arc& reverse = graph[static_cast<std::size_t>(arc.to)]
                                [static_cast<std::size_t>(arc.reverse)];
            arc.residual -= pushed;
            if (addOverflows(reverse.residual, pushed, &reverse.residual))
                return false;
            v = u;
        }
        if (addOverflows(flow, pushed, &flow)) return false;
    }
    for (std::size_t i = 0; i < edges->size(); ++i) {
        if (forward[i] == none) {
            (*edges)[i].flow = 0;
            continue;
        }
        const FlowEdge& e = (*edges)[i];
        const long long residual =
            graph[static_cast<std::size_t>(e.from)][forward[i]].residual;
        (*edges)[i].flow = e.capacity - residual;
    }
    *max_flow = flow;
    return true;
}

bool minCutFromFlow(int n, const std::vector<FlowEdge>& edges, int source,
                    int sink, MinCut* cut) {
    if (!cut || !graphSizeFits(n) || source < 0 || source >= n || sink < 0 ||
        sink >= n || source == sink)
        return false;
    for (const auto& e : edges) {
        if (e.from < 0 || e.from >= n || e.to < 0 || e.to >= n) return false;
        if (e.capacity < 0 || e.flow < 0 || e.flow > e.capacity) return false;
    }
    std::vector<std::vector<int>> residual(static_cast<std::size_t>(n));
    for (const auto& e : edges) {
        if (e.from == e.to) continue;
        if (e.capacity - e.flow > 0)
            residual[static_cast<std::size_t>(e.from)].push_back(e.to);
        if (e.flow > 0)
            residual[static_cast<std::size_t>(e.to)].push_back(e.from);
    }
    std::vector<bool> reachable(static_cast<std::size_t>(n), false);
    std::deque<int> queue;
    reachable[static_cast<std::size_t>(source)] = true;
    queue.push_back(source);
    while (!queue.empty()) {
        const int v = queue.front();
        queue.pop_front();
        for (int w : residual[static_cast<std::size_t>(v)]) {
            if (reachable[static_cast<std::size_t>(w)]) continue;
            reachable[static_cast<std::size_t>(w)] = true;
            queue.push_back(w);
        }
    }
    if (reachable[static_cast<std::size_t>(sink)]) return false;
    cut->value = 0;
    cut->sourceSide.clear();
    cut->cutEdges.clear();
    for (int v = 0; v < n; ++v) {
        if (reachable[static_cast<std::size_t>(v)]) cut->sourceSide.push_back(v);
    }
    for (const auto& e : edges) {
        if (e.from == e.to) continue;
        if (!reachable[static_cast<std::size_t>(e.from)] ||
            reachable[static_cast<std::size_t>(e.to)])
            continue;
        if (addOverflows(cut->value, e.capacity, &cut->value)) return false;
        cut->cutEdges.push_back(
            WeightedEdge{e.from, e.to, e.capacity});
    }
    return true;
}

std::vector<std::vector<int>> stronglyConnectedComponents(
    int n, const std::vector<std::pair<int, int>>& edges) {
    if (!graphSizeFits(n)) return {};
    std::vector<std::vector<int>> adjacency(static_cast<std::size_t>(n));
    for (const auto& [from, to] : edges)
        if (from >= 0 && from < n && to >= 0 && to < n)
            adjacency[static_cast<std::size_t>(from)].push_back(to);
    Tarjan tarjan(n, adjacency);
    tarjan.run();
    std::sort(tarjan.components.begin(), tarjan.components.end(),
              [](const std::vector<int>& a, const std::vector<int>& b) {
                  return a.empty() ? !b.empty() : (!b.empty() && a.front() < b.front());
              });
    return tarjan.components;
}

std::vector<std::pair<int, int>> bridges(
    int n, const std::vector<std::pair<int, int>>& edges) {
    if (!graphSizeFits(n)) return {};
    std::vector<std::vector<std::pair<int, int>>> adjacency(
        static_cast<std::size_t>(n));
    for (std::size_t i = 0; i < edges.size(); ++i) {
        const auto& [from, to] = edges[i];
        if (from < 0 || from >= n || to < 0 || to >= n) continue;
        adjacency[static_cast<std::size_t>(from)].push_back(
            {to, static_cast<int>(i)});
        adjacency[static_cast<std::size_t>(to)].push_back(
            {from, static_cast<int>(i)});
    }
    std::vector<int> disc(static_cast<std::size_t>(n), -1),
        low(static_cast<std::size_t>(n), 0);
    std::vector<std::pair<int, int>> result;
    int timer = 0;
    for (int v = 0; v < n; ++v)
        if (disc[static_cast<std::size_t>(v)] < 0)
            bridgeDfs(v, -1, n, adjacency, disc, low, timer, result);
    std::sort(result.begin(), result.end());
    return result;
}

bool isConnectedUndirected(int n, const std::vector<std::pair<int, int>>& edges) {
    if (n <= 0) return true;
    if (n > kMaxGraphVertices) return false;
    std::vector<std::vector<int>> adjacency(static_cast<std::size_t>(n));
    for (const auto& [from, to] : edges) {
        if (from < 0 || from >= n || to < 0 || to >= n) return false;
        adjacency[static_cast<std::size_t>(from)].push_back(to);
        adjacency[static_cast<std::size_t>(to)].push_back(from);
    }
    std::vector<char> seen(static_cast<std::size_t>(n), 0);
    std::vector<int> stack{0};
    seen[0] = 1;
    while (!stack.empty()) {
        const int v = stack.back();
        stack.pop_back();
        for (int to : adjacency[static_cast<std::size_t>(v)])
            if (!seen[static_cast<std::size_t>(to)]) {
                seen[static_cast<std::size_t>(to)] = 1;
                stack.push_back(to);
            }
    }
    for (char value : seen)
        if (!value) return false;
    return true;
}

bool kirchhoffSpanningTrees(int n,
                            const std::vector<std::vector<long long>>& adjacency,
                            long long* trees) {
    if (!trees || n < 0 || n > kMaxGraphVertices) return false;
    if (n == 0) {
        *trees = 0;
        return true;
    }
    if (n == 1) {
        *trees = 1;
        return true;
    }
    if (static_cast<int>(adjacency.size()) != n) return false;
    // Validate every row length before any symmetry read, so a malformed row
    // cannot be indexed through its mirror.
    for (int i = 0; i < n; ++i)
        if (static_cast<int>(adjacency[static_cast<std::size_t>(i)].size()) != n)
            return false;
    // The Laplacian is built from the first n-1 rows, so a malformed final row
    // would otherwise be read only by accident (or not at all).
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            const long long weight = adjacency[static_cast<std::size_t>(i)]
                                               [static_cast<std::size_t>(j)];
            if (weight < 0) return false;
            if (weight != adjacency[static_cast<std::size_t>(j)]
                                    [static_cast<std::size_t>(i)])
                return false;
        }
    }
    const int m = n - 1;
    std::vector<std::vector<long long>> laplacian(
        static_cast<std::size_t>(m), std::vector<long long>(static_cast<std::size_t>(m), 0));
    for (int i = 0; i < m; ++i) {
        long long degree = 0;
        for (int j = 0; j < n; ++j) {
            if (i == j) continue;
            const long long weight = adjacency[static_cast<std::size_t>(i)]
                                               [static_cast<std::size_t>(j)];
            if (addOverflows(degree, weight, &degree)) return false;
            if (j < m)
                laplacian[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)] =
                    -weight;
        }
        laplacian[static_cast<std::size_t>(i)][static_cast<std::size_t>(i)] = degree;
    }
    return bareissDeterminant(std::move(laplacian), trees);
}

bool hasEulerianCircuit(int n, const std::vector<std::pair<int, int>>& edges,
                        bool* out) {
    if (!out || n < 0 || n > kMaxGraphVertices) return false;
    std::vector<int> degree(static_cast<std::size_t>(n), 0);
    std::vector<char> used(static_cast<std::size_t>(n), 0);
    for (const auto& [from, to] : edges) {
        if (from < 0 || from >= n || to < 0 || to >= n) return false;
        ++degree[static_cast<std::size_t>(from)];
        ++degree[static_cast<std::size_t>(to)];
        used[static_cast<std::size_t>(from)] = 1;
        used[static_cast<std::size_t>(to)] = 1;
    }
    bool any = false;
    int start = -1;
    for (int i = 0; i < n; ++i) {
        if (used[static_cast<std::size_t>(i)]) {
            any = true;
            if (start < 0) start = i;
        }
    }
    if (!any) {
        *out = true;
        return true;
    }
    // Isolated vertices are irrelevant to an Eulerian circuit; only the
    // vertices that actually carry edges must lie in one component.
    std::vector<std::vector<int>> adjacency(static_cast<std::size_t>(n));
    for (const auto& [from, to] : edges) {
        adjacency[static_cast<std::size_t>(from)].push_back(to);
        adjacency[static_cast<std::size_t>(to)].push_back(from);
    }
    std::vector<char> seen(static_cast<std::size_t>(n), 0);
    std::vector<int> stack{start};
    seen[static_cast<std::size_t>(start)] = 1;
    while (!stack.empty()) {
        const int v = stack.back();
        stack.pop_back();
        for (int to : adjacency[static_cast<std::size_t>(v)])
            if (!seen[static_cast<std::size_t>(to)]) {
                seen[static_cast<std::size_t>(to)] = 1;
                stack.push_back(to);
            }
    }
    *out = true;
    for (int i = 0; i < n; ++i)
        if (used[static_cast<std::size_t>(i)] &&
            !seen[static_cast<std::size_t>(i)])
            *out = false;
    for (int d : degree)
        if (d % 2 != 0) *out = false;
    return true;
}

bool isBipartite(int n, const std::vector<std::pair<int, int>>& edges,
                 bool* out) {
    if (!out || n < 0 || n > kMaxGraphVertices) return false;
    std::vector<std::vector<int>> adjacency(static_cast<std::size_t>(n));
    for (const auto& [from, to] : edges) {
        if (from < 0 || from >= n || to < 0 || to >= n) return false;
        adjacency[static_cast<std::size_t>(from)].push_back(to);
        adjacency[static_cast<std::size_t>(to)].push_back(from);
    }
    std::vector<int> color(static_cast<std::size_t>(n), -1);
    for (int start = 0; start < n; ++start) {
        if (color[static_cast<std::size_t>(start)] >= 0) continue;
        color[static_cast<std::size_t>(start)] = 0;
        std::queue<int> queue;
        queue.push(start);
        while (!queue.empty()) {
            const int v = queue.front();
            queue.pop();
            for (int to : adjacency[static_cast<std::size_t>(v)]) {
                if (color[static_cast<std::size_t>(to)] < 0) {
                    color[static_cast<std::size_t>(to)] =
                        color[static_cast<std::size_t>(v)] ^ 1;
                    queue.push(to);
                } else if (color[static_cast<std::size_t>(to)] ==
                           color[static_cast<std::size_t>(v)]) {
                    *out = false;
                    return true;
                }
            }
        }
    }
    *out = true;
    return true;
}

int chromaticNumberSmall(int n, const std::vector<std::pair<int, int>>& edges,
                         int max_colors) {
    if (n < 0 || max_colors < 1 || n > 24) return -1;
    if (n == 0) return 0;
    std::vector<std::vector<char>> adjacent(
        static_cast<std::size_t>(n), std::vector<char>(static_cast<std::size_t>(n), 0));
    std::vector<int> degree(static_cast<std::size_t>(n), 0);
    for (const auto& [from, to] : edges) {
        if (from < 0 || from >= n || to < 0 || to >= n) return -1;
        if (from == to) return -1;
        if (adjacent[static_cast<std::size_t>(from)][static_cast<std::size_t>(to)])
            continue;
        adjacent[static_cast<std::size_t>(from)][static_cast<std::size_t>(to)] = 1;
        adjacent[static_cast<std::size_t>(to)][static_cast<std::size_t>(from)] = 1;
        ++degree[static_cast<std::size_t>(from)];
        ++degree[static_cast<std::size_t>(to)];
    }

    // DSATUR: colour the uncoloured vertex with the most differently coloured
    // neighbours, breaking ties by degree.  Colours are introduced in order, so
    // permutations of a colouring are never explored.  The node budget turns a
    // pathological instance into a refusal instead of a hang.
    std::vector<int> color(static_cast<std::size_t>(n), -1);
    std::vector<unsigned> saturation(static_cast<std::size_t>(n), 0);
    int maxColor = -1;
    std::size_t nodes = 0;
    bool exhausted = false;
    std::function<bool(int, int)> assign = [&](int colored, int colors) {
        if (colored == n) return true;
        if (++nodes > 2000000) {
            exhausted = true;
            return false;
        }
        int vertex = -1;
        int bestSaturation = -1;
        int bestDegree = -1;
        for (int v = 0; v < n; ++v) {
            if (color[static_cast<std::size_t>(v)] >= 0) continue;
            const int sat = popcount32(saturation[static_cast<std::size_t>(v)]);
            if (sat > bestSaturation ||
                (sat == bestSaturation &&
                 degree[static_cast<std::size_t>(v)] > bestDegree)) {
                vertex = v;
                bestSaturation = sat;
                bestDegree = degree[static_cast<std::size_t>(v)];
            }
        }
        if (vertex < 0) return true;
        const int limit = std::min(colors - 1, maxColor + 1);
        for (int c = 0; c <= limit; ++c) {
            if (saturation[static_cast<std::size_t>(vertex)] & (1u << c))
                continue;
            const int savedMax = maxColor;
            color[static_cast<std::size_t>(vertex)] = c;
            if (c > maxColor) maxColor = c;
            std::vector<int> touched;
            for (int u = 0; u < n; ++u) {
                if (color[static_cast<std::size_t>(u)] >= 0 ||
                    !adjacent[static_cast<std::size_t>(vertex)]
                             [static_cast<std::size_t>(u)])
                    continue;
                saturation[static_cast<std::size_t>(u)] |= 1u << c;
                touched.push_back(u);
            }
            if (assign(colored + 1, colors)) return true;
            color[static_cast<std::size_t>(vertex)] = -1;
            maxColor = savedMax;
            for (int u : touched) {
                unsigned mask = 0;
                for (int w = 0; w < n; ++w)
                    if (color[static_cast<std::size_t>(w)] >= 0 &&
                        adjacent[static_cast<std::size_t>(u)]
                                [static_cast<std::size_t>(w)])
                        mask |= 1u << color[static_cast<std::size_t>(w)];
                saturation[static_cast<std::size_t>(u)] = mask;
            }
            if (exhausted) return false;
        }
        return false;
    };
    for (int colors = 1; colors <= max_colors; ++colors) {
        std::fill(color.begin(), color.end(), -1);
        std::fill(saturation.begin(), saturation.end(), 0);
        maxColor = -1;
        nodes = 0;
        exhausted = false;
        if (assign(0, colors)) return colors;
        if (exhausted) return -1;
    }
    return -1;
}

bool hasHamiltonianCycle(int n, const std::vector<std::pair<int, int>>& edges,
                         bool* out) {
    if (!out || n < 0 || n > kMaxHamiltonianVertices) return false;
    // A simple cycle needs at least three vertices; K2 would otherwise count
    // the same edge twice as a cycle.
    if (n < 3) {
        *out = false;
        return true;
    }
    std::vector<std::vector<char>> adjacent(
        static_cast<std::size_t>(n), std::vector<char>(static_cast<std::size_t>(n), 0));
    for (const auto& [from, to] : edges) {
        if (from < 0 || from >= n || to < 0 || to >= n) return false;
        adjacent[static_cast<std::size_t>(from)][static_cast<std::size_t>(to)] = 1;
        adjacent[static_cast<std::size_t>(to)][static_cast<std::size_t>(from)] = 1;
    }

    // Held–Karp reachability: reachable[mask] is a bit set of the vertices at
    // which a path from 0 can end after visiting exactly `mask`.  This replaces
    // the factorial DFS that could lock the engine on a 20-vertex graph.
    const unsigned full = (1u << static_cast<unsigned>(n)) - 1u;
    std::vector<unsigned> reachable(static_cast<std::size_t>(full) + 1, 0);
    reachable[1] = 1; // the path that has visited only vertex 0
    for (unsigned mask = 1; mask <= full; ++mask) {
        unsigned ends = reachable[mask];
        while (ends != 0) {
            int v = 0;
            while ((ends & (1u << v)) == 0) ++v;
            ends &= ends - 1;
            for (int u = 0; u < n; ++u) {
                if ((mask & (1u << u)) ||
                    !adjacent[static_cast<std::size_t>(v)]
                             [static_cast<std::size_t>(u)])
                    continue;
                reachable[mask | (1u << u)] |= 1u << u;
            }
        }
    }
    const unsigned ends = reachable[full] & ~1u;
    for (int v = 1; v < n; ++v)
        if ((ends & (1u << v)) &&
            adjacent[static_cast<std::size_t>(v)][0]) {
            *out = true;
            return true;
        }
    *out = false;
    return true;
}

