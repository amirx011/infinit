// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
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
        std::vector<WeightedEdge> tree;
        long long total = 0;
        if (!infinit::discrete::kruskal(n, edges, &tree, &total)) {
            return codedFailure("bad_arguments");
        }
        std::ostringstream plain;
        plain << "MST weight = " << total;
        for (const auto& e : tree) plain << ", " << e.from << "-" << e.to;
        answerText(r, plain.str(),
                   "w(\\mathrm{MST}) = " + std::to_string(total));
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
    if (!infinit::discrete::dijkstra(n, edges, static_cast<int>(source),
                                     &distance, &parent)) {
        return codedFailure("bad_arguments");
    }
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

