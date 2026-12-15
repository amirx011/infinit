// Infinit Lab — discrete mathematics and probability workbenches: graphs implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// ------------------------------------------------------------------- graphs

// Distances print as integers; LLONG_MAX is the unreachable sentinel.
std::string renderDistanceRow(const std::vector<long long>& row, bool latex) {
    const long long infinity = std::numeric_limits<long long>::max();
    std::ostringstream out;
    out << (latex ? "(" : "[");
    for (std::size_t i = 0; i < row.size(); ++i) {
        if (i) out << (latex ? ",\\ " : ", ");
        if (row[i] == infinity) {
            out << (latex ? "\\infty" : "inf");
        } else {
            out << std::to_string(row[i]);
        }
    }
    out << (latex ? ")" : "]");
    return out.str();
}

Result graphPathsTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_graph_paths");
    long long n = 0;
    if (!intParam(req, "n", 4, &n)) return codedFailure("bad_arguments");
    if (n < 1 || n > 200) return codedFailure("bad_arguments");
    std::vector<EdgeSpec> specs;
    if (!parseEdges(req.listText("edges", "0-1:1,1-2:1,2-3:1,0-2:4"), &specs)) {
        return codedFailure("bad_arguments");
    }
    long long source = 0, sink = 0;
    if (!intParam(req, "source", 0, &source) ||
        !intParam(req, "sink", n - 1, &sink)) {
        return codedFailure("bad_arguments");
    }
    if (source < 0 || sink < 0 || source >= n || sink >= n) {
        return codedFailure("bad_arguments");
    }
    std::vector<WeightedEdge> edges;
    for (const auto& e : specs) {
        if (e.from < 0 || e.to < 0 || e.from >= n || e.to >= n) {
            return codedFailure("bad_arguments");
        }
        edges.push_back(WeightedEdge{e.from, e.to, e.weight});
    }
    const std::string task = req.text("task", "shortest");
    addStep(r, "step.title.read_the_inputs",
            Sym(std::to_string(n) + " vertices, " + std::to_string(edges.size()) +
                " edges"), "step.note.algorithm_runs_on_the_given_data");
    if (task == "mst") {
        const std::string method = req.text("method", "kruskal");
        if (method != "kruskal" && method != "prim") {
            return codedFailure("bad_arguments");
        }
        std::vector<WeightedEdge> reference;
        long long referenceTotal = 0;
        if (!infinit::discrete::kruskal(n, edges, &reference,
                                        &referenceTotal)) {
            return codedFailure("bad_arguments");
        }
        std::vector<WeightedEdge> tree = reference;
        long long total = referenceTotal;
        if (method == "prim") {
            if (!infinit::discrete::prim(n, edges, &tree, &total)) {
                return codedFailure("bad_arguments");
            }
            addStep(r, "step.title.discrete_prim",
                    Sym("start at 0; repeatedly add the lightest edge that "
                        "leaves the visited set"),
                    "step.note.discrete_prim");
        }
        // Kruskal's decision table: every edge in sorted order, whether it
        // joined two components, and the running total.  The trace must
        // reproduce the reference tree.
        std::vector<infinit::discrete::KruskalRound> rounds;
        std::vector<WeightedEdge> traced;
        long long tracedTotal = 0;
        if (!infinit::discrete::kruskalRounds(n, edges, &rounds, &traced,
                                              &tracedTotal)) {
            return codedFailure("bad_arguments");
        }
        std::ostringstream table;
        for (std::size_t i = 0; i < rounds.size(); ++i) {
            if (i) table << ", ";
            table << rounds[i].edge.from << "-" << rounds[i].edge.to
                  << (rounds[i].accepted ? " add" : " skip");
            if (rounds[i].accepted) table << " -> " << rounds[i].total;
        }
        if (rounds.empty()) table << "no edge needed";
        addStep(r, "step.title.discrete_kruskal_rounds", Sym(table.str()),
                "step.note.discrete_kruskal_rounds");

        bool roundsOk = tracedTotal == referenceTotal &&
                        traced.size() == reference.size();
        {
            std::vector<int> parent(static_cast<std::size_t>(n));
            for (int v = 0; v < n; ++v)
                parent[static_cast<std::size_t>(v)] = v;
            auto root = [&](int v) {
                while (parent[static_cast<std::size_t>(v)] != v)
                    v = parent[static_cast<std::size_t>(v)];
                return v;
            };
            long long replayTotal = 0;
            int accepted = 0;
            for (const auto& round : rounds) {
                const int a = root(round.edge.from);
                const int b = root(round.edge.to);
                if (round.accepted) {
                    if (a == b) roundsOk = false;
                    else parent[static_cast<std::size_t>(a)] = b;
                    if (__builtin_add_overflow(replayTotal, round.edge.weight,
                                               &replayTotal))
                        roundsOk = false;
                    ++accepted;
                } else if (a != b) {
                    roundsOk = false;
                }
                if (round.total != replayTotal) roundsOk = false;
            }
            if (replayTotal != total || accepted != n - 1) roundsOk = false;
        }
        addCheck(r, "check.discrete_kruskal_rounds", roundsOk, "", "",
                 "each accepted edge joins two components and the totals add up");

        std::ostringstream plain;
        plain << "MST weight = " << total;
        plain << (method == "prim" ? " (Prim order: " : ", ");
        for (std::size_t i = 0; i < tree.size(); ++i) {
            if (i) plain << ", ";
            plain << tree[i].from << "-" << tree[i].to;
        }
        if (method == "prim") plain << ")";
        answerText(r, plain.str(),
                   "w(\\mathrm{MST}) = " + std::to_string(total));
        r.functions.push_back("method = " + method);
        r.functions.push_back("order = " + [&] {
            std::ostringstream row;
            for (std::size_t i = 0; i < tree.size(); ++i) {
                if (i) row << ", ";
                row << tree[i].from << "-" << tree[i].to;
            }
            return row.str();
        }());

        // The answer is a tree: n - 1 edges, no cycle, connected, and its
        // weights sum to the reported total.
        bool treeOk = static_cast<int>(tree.size()) == n - 1;
        std::vector<int> parent(static_cast<std::size_t>(n));
        for (int v = 0; v < n; ++v) parent[static_cast<std::size_t>(v)] = v;
        auto findRoot = [&](int v) {
            while (parent[static_cast<std::size_t>(v)] != v) {
                const int next = parent[static_cast<std::size_t>(v)];
                parent[static_cast<std::size_t>(v)] =
                    parent[static_cast<std::size_t>(next)];
                v = next;
            }
            return v;
        };
        long long sum = 0;
        for (const auto& e : tree) {
            const int a = findRoot(e.from), b = findRoot(e.to);
            if (a == b) treeOk = false;
            else parent[static_cast<std::size_t>(a)] = b;
            if (__builtin_add_overflow(sum, e.weight, &sum)) treeOk = false;
        }
        if (sum != total) treeOk = false;
        if (n > 1 && !tree.empty()) {
            const int root = findRoot(0);
            for (int v = 1; v < n; ++v)
                if (findRoot(v) != root) treeOk = false;
        }
        addCheck(r, "check.discrete_mst_tree", treeOk, "", "",
                 "n - 1 edges, acyclic, connected, weights sum to the total");

        // Cut-optimality certificate: for every tree edge, the lightest graph
        // edge crossing the cut induced by removing it weighs at least as much.
        bool cutOk = true;
        for (std::size_t skip = 0; skip < tree.size(); ++skip) {
            std::vector<int> side(static_cast<std::size_t>(n), 0);
            std::vector<std::vector<int>> kept(static_cast<std::size_t>(n));
            for (std::size_t i = 0; i < tree.size(); ++i) {
                if (i == skip) continue;
                kept[static_cast<std::size_t>(tree[i].from)].push_back(
                    tree[i].to);
                kept[static_cast<std::size_t>(tree[i].to)].push_back(
                    tree[i].from);
            }
            std::vector<int> queue{tree[skip].from};
            side[static_cast<std::size_t>(tree[skip].from)] = 1;
            for (std::size_t head = 0; head < queue.size(); ++head) {
                const int v = queue[head];
                for (int w : kept[static_cast<std::size_t>(v)]) {
                    if (side[static_cast<std::size_t>(w)]) continue;
                    side[static_cast<std::size_t>(w)] = 1;
                    queue.push_back(w);
                }
            }
            for (const auto& e : edges) {
                if (!side[static_cast<std::size_t>(e.from)] ||
                    side[static_cast<std::size_t>(e.to)])
                    continue;
                if (e.weight < tree[skip].weight) cutOk = false;
            }
        }
        addCheck(r, "check.discrete_mst_cut", cutOk, "", "",
                 "every tree edge is the lightest edge across its cut");
        if (method == "prim") {
            addCheck(r, "check.discrete_mst_matches_kruskal",
                     total == referenceTotal, "", "",
                     "Prim and Kruskal agree on the minimum weight");
        }
        addCheck(r, "check.algorithm_completed", true);
        return r;
    }
    if (task == "maxflow") {
        std::vector<infinit::discrete::FlowEdge> flow;
        for (const auto& e : edges) {
            flow.push_back(infinit::discrete::FlowEdge{e.from, e.to, e.weight});
        }
        long long value = 0;
        if (!infinit::discrete::edmondsKarp(n, &flow,
                                            static_cast<int>(source),
                                            static_cast<int>(sink), &value)) {
            return codedFailure("bad_arguments");
        }
        answerText(r, "max flow = " + std::to_string(value),
                   "f_{\\max} = " + std::to_string(value));

        // Per-edge flow, and the minimum cut that certifies the value.
        for (const auto& e : flow) {
            if (e.from == e.to) continue;
            r.functions.push_back("flow " + std::to_string(e.from) + "-" +
                                  std::to_string(e.to) + " = " +
                                  std::to_string(e.flow) + "/" +
                                  std::to_string(e.capacity));
        }
        infinit::discrete::MinCut cut;
        const bool cutOk = infinit::discrete::minCutFromFlow(
            static_cast<int>(n), flow, static_cast<int>(source),
            static_cast<int>(sink), &cut);
        if (!cutOk) {
            addCheck(r, "check.discrete_maxflow_mincut", false, "", "",
                     "the residual network has no s-t path");
            return r;
        }
        std::ostringstream sideText;
        sideText << "{";
        for (std::size_t i = 0; i < cut.sourceSide.size(); ++i) {
            if (i) sideText << ", ";
            sideText << cut.sourceSide[i];
        }
        sideText << "}";
        std::ostringstream cutText;
        for (std::size_t i = 0; i < cut.cutEdges.size(); ++i) {
            if (i) cutText << ", ";
            cutText << cut.cutEdges[i].from << "-" << cut.cutEdges[i].to <<
                " (" << cut.cutEdges[i].weight << ")";
        }
        r.functions.push_back("min_cut_S = " + sideText.str());
        r.functions.push_back("min_cut_edges = " + cutText.str());
        r.functions.push_back("min_cut_capacity = " +
                              std::to_string(cut.value));
        addStep(r, "step.title.discrete_mincut",
                Sym("S = " + sideText.str() + ", capacity " +
                    std::to_string(cut.value)),
                "step.note.discrete_mincut");

        // Conservation and capacity bounds over the printed flow, with the
        // value as the net outflow of the source.
        std::vector<long long> net(static_cast<std::size_t>(n), 0);
        bool flowOk = true;
        for (const auto& e : flow) {
            if (e.from == e.to) continue;
            if (e.flow < 0 || e.flow > e.capacity) flowOk = false;
            if (__builtin_add_overflow(net[static_cast<std::size_t>(e.from)],
                                       e.flow,
                                       &net[static_cast<std::size_t>(e.from)]) ||
                __builtin_sub_overflow(net[static_cast<std::size_t>(e.to)],
                                       e.flow,
                                       &net[static_cast<std::size_t>(e.to)])) {
                flowOk = false;
            }
        }
        for (int v = 0; v < n; ++v) {
            if (v == source || v == sink) continue;
            if (net[static_cast<std::size_t>(v)] != 0) flowOk = false;
        }
        if (net[static_cast<std::size_t>(source)] != value) flowOk = false;
        if (net[static_cast<std::size_t>(sink)] != -value) flowOk = false;
        addCheck(r, "check.discrete_maxflow_conservation", flowOk, "", "",
                 "capacity bounds and flow conservation at every vertex");
        // The cut is saturated: no forward edge leaves S with spare capacity.
        bool saturated = true;
        for (const auto& e : flow) {
            if (e.from == e.to) continue;
            const bool fromSide =
                std::find(cut.sourceSide.begin(), cut.sourceSide.end(),
                          e.from) != cut.sourceSide.end();
            const bool toSide =
                std::find(cut.sourceSide.begin(), cut.sourceSide.end(), e.to) !=
                cut.sourceSide.end();
            if (fromSide && !toSide && e.flow != e.capacity) saturated = false;
        }
        addCheck(r, "check.discrete_maxflow_mincut",
                 cut.value == value && saturated, "", "",
                 "cut capacity = max flow and every cut edge is saturated");
        addCheck(r, "check.algorithm_completed", true);
        return r;
    }
    if (task == "bellman_ford") {
        std::vector<infinit::discrete::BellmanFordRound> rounds;
        std::vector<long long> distance;
        std::vector<int> parent;
        bool negative = false;
        if (!infinit::discrete::bellmanFordRounds(
                static_cast<int>(n), edges, static_cast<int>(source), &rounds,
                &distance, &parent, &negative)) {
            return codedFailure("bad_arguments");
        }
        std::ostringstream plain;
        std::ostringstream latex;
        plain << "Bellman-Ford from " << source << ": ";
        latex << "\\text{Bellman-Ford from } " << source << ":\\ ";
        for (std::size_t r = 0; r < rounds.size(); ++r) {
            if (r) {
                plain << "; ";
                latex << ",\\ ";
            }
            plain << "round " << (r + 1) << ": "
                  << renderDistanceRow(rounds[r].distance, false);
            latex << "\\text{round } " << (r + 1) << ": "
                  << renderDistanceRow(rounds[r].distance, true);
        }
        plain << (negative ? "; reachable negative cycle"
                           : "; no negative cycle");
        latex << (negative ? ";\\ \\text{reachable negative cycle}"
                           : ";\\ \\text{no negative cycle}");
        addStep(r, "step.title.relax_the_edges",
                Sym("relaxation rounds: " + std::to_string(rounds.size())),
                "step.note.algorithm_runs_on_the_given_data");
        answerText(r, plain.str(), latex.str());
        addCheck(r, "check.algorithm_completed", true);
        addCheck(r, "check.no_negative_cycle", !negative);
        return r;
    }
    if (task == "floyd") {
        std::vector<std::vector<long long>> matrix;
        bool negative = false;
        if (!infinit::discrete::floydWarshall(
                static_cast<int>(n), edges, &matrix, &negative)) {
            return codedFailure("bad_arguments");
        }
        std::ostringstream plain;
        std::ostringstream latex;
        plain << "Floyd-Warshall: ";
        latex << "\\text{Floyd-Warshall}:\\ ";
        for (std::size_t i = 0; i < matrix.size(); ++i) {
            if (i) {
                plain << "; ";
                latex << ",\\ ";
            }
            plain << renderDistanceRow(matrix[i], false);
            latex << renderDistanceRow(matrix[i], true);
        }
        plain << (negative ? "; negative cycle" : "; no negative cycle");
        latex << (negative ? ";\\ \\text{negative cycle}"
                           : ";\\ \\text{no negative cycle}");
        addStep(r, "step.title.compare_every_pair",
                Sym("all-pairs distance matrix, " +
                    std::to_string(matrix.size()) + " vertices"),
                "step.note.algorithm_runs_on_the_given_data");
        answerText(r, plain.str(), latex.str());
        addCheck(r, "check.algorithm_completed", true);
        addCheck(r, "check.no_negative_cycle", !negative);
        return r;
    }
    if (task == "order") {
        std::vector<std::pair<int, int>> pairs;
        pairs.reserve(specs.size());
        for (const auto& e : specs) pairs.push_back({e.from, e.to});
        infinit::discrete::DepthFirstOrder order;
        if (!infinit::discrete::depthFirstOrder(
                static_cast<int>(n), pairs, static_cast<int>(source), &order))
            return codedFailure("bad_arguments");

        std::ostringstream times;
        times << "d/f:";
        for (int v = 0; v < n; ++v) {
            if (v) times << ",";
            times << " " << v << ":["
                  << order.discovery[static_cast<std::size_t>(v)] << ","
                  << order.finish[static_cast<std::size_t>(v)] << "]";
        }
        addStep(r, "step.title.discrete_dfs_times", Sym(times.str()),
                "step.note.discrete_dfs_times");

        const char* kinds[4] = {"tree", "back", "forward", "cross"};
        std::ostringstream classes;
        for (std::size_t i = 0; i < order.classes.size(); ++i) {
            if (i) classes << ", ";
            classes << order.classes[i].from << "-" << order.classes[i].to
                    << " " << kinds[order.classes[i].kind];
        }
        addStep(r, "step.title.discrete_edge_classes", Sym(classes.str()),
                "step.note.discrete_edge_classes");

        const auto components =
            infinit::discrete::stronglyConnectedComponents(
                static_cast<int>(n), pairs);
        std::ostringstream scc;
        for (std::size_t i = 0; i < components.size(); ++i) {
            if (i) scc << "; ";
            scc << "{";
            for (std::size_t j = 0; j < components[i].size(); ++j) {
                if (j) scc << ", ";
                scc << components[i][j];
            }
            scc << "}";
        }
        addStep(r, "step.title.discrete_scc", Sym(scc.str()),
                "step.note.discrete_scc");

        std::string answer;
        std::string answerLatex;
        if (order.acyclic) {
            std::ostringstream topo;
            for (std::size_t i = 0; i < order.topological.size(); ++i) {
                if (i) topo << ", ";
                topo << order.topological[i];
            }
            addStep(r, "step.title.discrete_topological", Sym(topo.str()),
                    "step.note.discrete_topological");
            answer = "topological order: " + topo.str();
            answerLatex = "\\text{topological order: }" + topo.str();
        } else {
            // The first back edge closes a cycle with the parent chain.
            int backFrom = -1, backTo = -1;
            for (const auto& edge : order.classes) {
                if (edge.kind != 1) continue;
                backFrom = edge.from;
                backTo = edge.to;
                break;
            }
            std::vector<int> path;
            int cursor = backFrom;
            while (cursor != -1 && cursor != backTo) {
                path.push_back(cursor);
                cursor = order.parent[static_cast<std::size_t>(cursor)];
            }
            path.push_back(backTo);
            std::reverse(path.begin(), path.end());
            std::ostringstream cycle;
            for (std::size_t i = 0; i < path.size(); ++i) {
                if (i) cycle << " -> ";
                cycle << path[i];
            }
            cycle << " -> " << backTo;
            addStep(r, "step.title.discrete_cycle", Sym(cycle.str()),
                    "step.note.discrete_cycle");
            r.warnings.push_back("warning.discrete_graph_cycle");
            answer = "directed cycle " + cycle.str() + "; no topological order";
            answerLatex = "\\text{no topological order; cycle }" + cycle.str();
        }

        // Timestamps are 1..2n each once, and every parent was discovered
        // before its child and finishes after it.
        bool timestampsOk = true;
        std::vector<char> used(static_cast<std::size_t>(2 * n + 1), 0);
        for (int v = 0; v < n; ++v) {
            const int d = order.discovery[static_cast<std::size_t>(v)];
            const int f = order.finish[static_cast<std::size_t>(v)];
            if (d < 1 || f > 2 * n || d >= f) timestampsOk = false;
            else {
                if (used[static_cast<std::size_t>(d)]) timestampsOk = false;
                if (used[static_cast<std::size_t>(f)]) timestampsOk = false;
                used[static_cast<std::size_t>(d)] = 1;
                used[static_cast<std::size_t>(f)] = 1;
            }
            const int parent = order.parent[static_cast<std::size_t>(v)];
            if (parent != -1 &&
                !(order.discovery[static_cast<std::size_t>(parent)] < d &&
                  f < order.finish[static_cast<std::size_t>(parent)]))
                timestampsOk = false;
        }
        addCheck(r, "check.discrete_dfs_times", timestampsOk);

        // Each recorded class must satisfy its interval description, and a
        // tree edge must be the parent edge.
        bool classesOk = true;
        for (const auto& edge : order.classes) {
            const int du = order.discovery[static_cast<std::size_t>(edge.from)];
            const int df = order.finish[static_cast<std::size_t>(edge.from)];
            const int dv = order.discovery[static_cast<std::size_t>(edge.to)];
            const int vf = order.finish[static_cast<std::size_t>(edge.to)];
            bool ok = false;
            if (edge.kind == 0) {
                ok = order.parent[static_cast<std::size_t>(edge.to)] ==
                         edge.from &&
                     du < dv && vf < df;
            } else if (edge.kind == 1) {
                ok = dv <= du && df <= vf;
            } else if (edge.kind == 2) {
                ok = du < dv && vf < df;
            } else {
                ok = vf < du;
            }
            if (!ok) classesOk = false;
        }
        addCheck(r, "check.discrete_edge_classes", classesOk);

        bool topologicalOk = true;
        if (order.acyclic) {
            if (order.topological.size() != static_cast<std::size_t>(n))
                topologicalOk = false;
            std::vector<int> position(static_cast<std::size_t>(n), -1);
            for (std::size_t i = 0; i < order.topological.size(); ++i)
                position[static_cast<std::size_t>(order.topological[i])] =
                    static_cast<int>(i);
            std::vector<char> seen(static_cast<std::size_t>(n), 0);
            for (std::size_t i = 0; i < order.topological.size(); ++i) {
                const int v = order.topological[i];
                if (v < 0 || v >= n || seen[static_cast<std::size_t>(v)])
                    topologicalOk = false;
                seen[static_cast<std::size_t>(v)] = 1;
            }
            for (const auto& edge : pairs)
                if (!(position[static_cast<std::size_t>(edge.first)] <
                      position[static_cast<std::size_t>(edge.second)]))
                    topologicalOk = false;
        } else {
            topologicalOk = order.topological.empty();
        }
        addCheck(r, "check.discrete_topological", topologicalOk);

        // The components partition the vertices, and a back edge never leaves
        // its component.
        bool sccOk = !components.empty();
        std::vector<int> componentOf(static_cast<std::size_t>(n), -1);
        for (std::size_t i = 0; i < components.size(); ++i)
            for (const int v : components[i]) {
                if (v < 0 || v >= n || componentOf[static_cast<std::size_t>(v)] != -1)
                    sccOk = false;
                else
                    componentOf[static_cast<std::size_t>(v)] =
                        static_cast<int>(i);
            }
        for (int v = 0; v < n; ++v)
            if (componentOf[static_cast<std::size_t>(v)] == -1) sccOk = false;
        for (const auto& edge : order.classes)
            if (edge.kind == 1 &&
                componentOf[static_cast<std::size_t>(edge.from)] !=
                    componentOf[static_cast<std::size_t>(edge.to)])
                sccOk = false;
        if (order.acyclic)
            for (const auto& component : components)
                if (component.size() != 1) sccOk = false;
        addCheck(r, "check.discrete_scc", sccOk);

        answerText(r, answer, answerLatex);
        return r;
    }
    if (task == "bfs" || task == "dfs") {
        std::vector<std::pair<int, int>> pairs;
        pairs.reserve(specs.size());
        for (const auto& e : specs) pairs.push_back({e.from, e.to});
        infinit::discrete::TraversalTrace trace;
        const int start = static_cast<int>(source);
        const bool ran =
            task == "bfs"
                ? infinit::discrete::breadthFirstTrace(
                      static_cast<int>(n), pairs, start, &trace)
                : infinit::discrete::depthFirstTrace(
                      static_cast<int>(n), pairs, start, &trace);
        if (!ran) return codedFailure("bad_arguments");
        std::ostringstream plain;
        plain << (task == "bfs" ? "BFS" : "DFS") << " from " << source
              << ": visit order ";
        for (std::size_t i = 0; i < trace.order.size(); ++i) {
            if (i) plain << ", ";
            plain << trace.order[i];
        }
        plain << "; " << (task == "bfs" ? "queue" : "stack")
              << " after each visit: ";
        for (std::size_t i = 0; i < trace.frontier.size(); ++i) {
            if (i) plain << " | ";
            plain << "[";
            for (std::size_t j = 0; j < trace.frontier[i].size(); ++j) {
                if (j) plain << ", ";
                plain << trace.frontier[i][j];
            }
            plain << "]";
        }
        std::string orderLatex;
        for (std::size_t i = 0; i < trace.order.size(); ++i) {
            if (i) orderLatex += ",";
            orderLatex += std::to_string(trace.order[i]);
        }
        addStep(r, "step.title.run_the_traversal",
                Sym("visit order: " + orderLatex),
                "step.note.algorithm_runs_on_the_given_data");
        answerText(r, plain.str(),
                   "\\text{" + std::string(task == "bfs" ? "BFS" : "DFS") +
                       " from } " + std::to_string(source) + ":\\ " +
                       orderLatex);
        // Certify the trace: every reachable vertex appears exactly once.
        std::vector<std::vector<int>> adjacency(static_cast<std::size_t>(n));
        for (const auto& e : pairs)
            adjacency[static_cast<std::size_t>(e.first)].push_back(e.second);
        std::vector<char> reachable(static_cast<std::size_t>(n), 0);
        std::vector<int> pending{start};
        reachable[static_cast<std::size_t>(start)] = 1;
        while (!pending.empty()) {
            const int vertex = pending.back();
            pending.pop_back();
            for (const int next : adjacency[static_cast<std::size_t>(vertex)]) {
                if (reachable[static_cast<std::size_t>(next)]) continue;
                reachable[static_cast<std::size_t>(next)] = 1;
                pending.push_back(next);
            }
        }
        bool covers = true;
        std::vector<char> seen(static_cast<std::size_t>(n), 0);
        for (const int vertex : trace.order) {
            if (seen[static_cast<std::size_t>(vertex)]) covers = false;
            seen[static_cast<std::size_t>(vertex)] = 1;
        }
        for (std::size_t v = 0; v < static_cast<std::size_t>(n); ++v) {
            if (reachable[v] != seen[v]) covers = false;
        }
        addCheck(r, "check.traversal_covers_reachable_vertices", covers);
        return r;
    }
    std::vector<long long> distance;
    std::vector<int> parent;
    std::vector<infinit::discrete::DijkstraRound> rounds;
    if (!infinit::discrete::dijkstraRounds(n, edges,
                                           static_cast<int>(source), &rounds,
                                           &distance, &parent)) {
        return codedFailure("bad_arguments");
    }
    std::ostringstream table;
    for (std::size_t i = 0; i < rounds.size(); ++i) {
        if (i) table << "; ";
        table << "settle " << rounds[i].settled << " "
              << renderDistanceRow(rounds[i].distance, false);
    }
    addStep(r, "step.title.discrete_dijkstra_rounds", Sym(table.str()),
            "step.note.discrete_dijkstra_rounds");

    // The settled distances are final: every row keeps the settled vertex at
    // the reported distance, the rows only improve, and the last row is the
    // answer vector.  Each vertex is settled at most once.
    bool roundsOk = !rounds.empty();
    if (!rounds.empty() &&
        rounds.back().distance != distance) roundsOk = false;
    std::vector<char> settledOnce(static_cast<std::size_t>(n), 0);
    for (std::size_t i = 0; i < rounds.size(); ++i) {
        const auto& row = rounds[i];
        if (row.settled < 0 || row.settled >= n ||
            row.distance.size() != static_cast<std::size_t>(n))
            roundsOk = false;
        else {
            if (settledOnce[static_cast<std::size_t>(row.settled)])
                roundsOk = false;
            settledOnce[static_cast<std::size_t>(row.settled)] = 1;
            if (row.distance[static_cast<std::size_t>(row.settled)] !=
                distance[static_cast<std::size_t>(row.settled)])
                roundsOk = false;
        }
        if (i > 0) {
            for (int v = 0; v < n; ++v)
                if (row.distance[static_cast<std::size_t>(v)] >
                    rounds[i - 1].distance[static_cast<std::size_t>(v)])
                    roundsOk = false;
        }
    }
    addCheck(r, "check.discrete_dijkstra_rounds", roundsOk, "", "",
             "settled distances never change and the rows only decrease");

    const long long d = distance[static_cast<std::size_t>(sink)];
    std::ostringstream plain;
    plain << "distance(" << source << " -> " << sink << ") = ";
    if (d >= std::numeric_limits<long long>::max() / 4) {
        plain << "unreachable";
        answerText(r, plain.str(), "\\text{unreachable}");
        r.closedForm = true;
        addCheck(r, "check.algorithm_completed", true);
        return r;
    }
    plain << d;
    answerText(r, plain.str(),
               "d(" + std::to_string(source) + "," + std::to_string(sink) +
                   ") = " + std::to_string(d));
    addCheck(r, "check.algorithm_completed", d >= 0);
    return r;
}

Result graphStructureTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_graph_structure");
    long long n = 0;
    if (!intParam(req, "n", 4, &n)) return codedFailure("bad_arguments");
    if (n < 1 || n > 64) return codedFailure("bad_arguments");
    std::vector<EdgeSpec> specs;
    if (!parseEdges(req.listText("edges", "0-1,1-2,2-3,3-0"), &specs)) {
        return codedFailure("bad_arguments");
    }
    std::vector<std::pair<int, int>> edges;
    for (const auto& e : specs) {
        if (e.from < 0 || e.to < 0 || e.from >= n || e.to >= n) {
            return codedFailure("bad_arguments");
        }
        edges.push_back({e.from, e.to});
    }
    const std::string task = req.text("task", "connectivity");
    std::string plain;
    std::string latex;
    bool ok = true;
    if (task == "bipartite") {
        bool bipartite = false;
        if (!infinit::discrete::isBipartite(static_cast<int>(n), edges,
                                            &bipartite)) {
            return codedFailure("bad_arguments");
        }
        plain = bipartite ? "bipartite" : "not bipartite";
        latex = bipartite ? "\\text{bipartite}" : "\\text{not bipartite}";
    } else if (task == "eulerian") {
        bool eulerian = false;
        if (!infinit::discrete::hasEulerianCircuit(static_cast<int>(n), edges,
                                                   &eulerian)) {
            return codedFailure("bad_arguments");
        }
        plain = eulerian ? "Eulerian circuit" : "no Eulerian circuit";
        latex = "\\text{" + plain + "}";
    } else if (task == "chromatic") {
        const int chi = infinit::discrete::chromaticNumberSmall(
            static_cast<int>(n), edges);
        if (chi < 0) return codedFailure("number_too_large");
        plain = "chromatic number = " + std::to_string(chi);
        latex = "\\chi(G) = " + std::to_string(chi);
    } else if (task == "trees") {
        std::vector<std::vector<long long>> adjacency(
            static_cast<std::size_t>(n),
            std::vector<long long>(static_cast<std::size_t>(n), 0));
        for (const auto& e : edges) {
            adjacency[static_cast<std::size_t>(e.first)]
                     [static_cast<std::size_t>(e.second)] += 1;
            adjacency[static_cast<std::size_t>(e.second)]
                     [static_cast<std::size_t>(e.first)] += 1;
        }
        long long count = 0;
        if (!infinit::discrete::kirchhoffSpanningTrees(
                static_cast<int>(n), adjacency, &count)) {
            return codedFailure("integer_overflow");
        }
        plain = "spanning trees = " + std::to_string(count);
        latex = "\\tau(G) = " + std::to_string(count);
    } else {
        const bool connected =
            infinit::discrete::isConnectedUndirected(static_cast<int>(n), edges);
        plain = connected ? "connected" : "disconnected";
        latex = connected ? "\\text{connected}" : "\\text{disconnected}";
    }
    addStep(r, "step.title.run_the_algorithm",
            Sym(std::to_string(n) + " vertices, " + std::to_string(edges.size()) +
                " edges"), "step.note.algorithm_runs_on_the_given_data");
    answerText(r, plain, latex);
    addCheck(r, "check.algorithm_completed", ok);
    return r;
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
