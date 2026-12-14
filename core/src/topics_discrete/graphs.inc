// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// ------------------------------------------------------------------- graphs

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

