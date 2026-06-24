#include "min_chain_cover/chain_cover.h"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <limits>
#include <ostream>
#include <queue>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>

namespace mcc {
namespace {

int popcount64(std::uint64_t value) {
    return __builtin_popcountll(value);
}

struct Matching {
    int size = 0;
    std::vector<int> left_to_right;
    std::vector<int> right_to_left;
};

std::vector<std::vector<int>> buildReachabilityBipartiteGraph(const Reachability& reach) {
    int n = reach.size();
    std::vector<std::vector<int>> graph(n);
    for (int u = 0; u < n; ++u) {
        for (int v = 0; v < n; ++v) {
            if (u != v && reach.get(u, v)) {
                graph[u].push_back(v);
            }
        }
    }
    return graph;
}

Matching hopcroftKarp(const std::vector<std::vector<int>>& graph) {
    int n = static_cast<int>(graph.size());
    Matching matching;
    matching.left_to_right.assign(n, -1);
    matching.right_to_left.assign(n, -1);

    std::vector<int> dist(n, -1);

    auto bfs = [&]() {
        std::queue<int> q;
        bool found_free_right = false;
        for (int u = 0; u < n; ++u) {
            if (matching.left_to_right[u] == -1) {
                dist[u] = 0;
                q.push(u);
            } else {
                dist[u] = -1;
            }
        }

        while (!q.empty()) {
            int u = q.front();
            q.pop();
            for (int v : graph[u]) {
                int next_left = matching.right_to_left[v];
                if (next_left == -1) {
                    found_free_right = true;
                } else if (dist[next_left] == -1) {
                    dist[next_left] = dist[u] + 1;
                    q.push(next_left);
                }
            }
        }
        return found_free_right;
    };

    std::function<bool(int)> dfs = [&](int u) {
        for (int v : graph[u]) {
            int next_left = matching.right_to_left[v];
            if (next_left == -1 || (dist[next_left] == dist[u] + 1 && dfs(next_left))) {
                matching.left_to_right[u] = v;
                matching.right_to_left[v] = u;
                return true;
            }
        }
        dist[u] = -1;
        return false;
    };

    while (bfs()) {
        for (int u = 0; u < n; ++u) {
            if (matching.left_to_right[u] == -1 && dfs(u)) {
                ++matching.size;
            }
        }
    }

    return matching;
}

bool hasOriginalEdge(const Dag& dag, int from, int to) {
    for (int v : dag.adjacency()[from]) {
        if (v == to) {
            return true;
        }
    }
    return false;
}

void indent(std::ostream& out, int spaces) {
    for (int i = 0; i < spaces; ++i) {
        out << ' ';
    }
}

std::string jsonEscape(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (char ch : value) {
        switch (ch) {
            case '"':
                escaped += "\\\"";
                break;
            case '\\':
                escaped += "\\\\";
                break;
            case '\b':
                escaped += "\\b";
                break;
            case '\f':
                escaped += "\\f";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped += ch;
                break;
        }
    }
    return escaped;
}

bool edgeInList(const std::vector<Edge>& edges, int from, int to) {
    for (const Edge& edge : edges) {
        if (edge.from == from && edge.to == to) {
            return true;
        }
    }
    return false;
}

std::string edgeSetSignature(std::vector<Edge> edges) {
    std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) {
        if (a.from != b.from) {
            return a.from < b.from;
        }
        return a.to < b.to;
    });

    std::ostringstream out;
    for (const Edge& edge : edges) {
        out << edge.from << ">" << edge.to << ";";
    }
    return out.str();
}

struct AugmentationSearchState {
    Dag dag;
    ChainCoverResult cover;
    int critical_path = 0;
    std::vector<Edge> added_edges;
};

bool isBetterSolution(
    const AugmentationSearchState& candidate,
    const AugmentationSearchState& incumbent,
    int target_chain_count) {
    bool candidate_exact = candidate.cover.chain_count == target_chain_count;
    bool incumbent_exact = incumbent.cover.chain_count == target_chain_count;
    if (candidate_exact != incumbent_exact) {
        return candidate_exact;
    }
    if (candidate.critical_path != incumbent.critical_path) {
        return candidate.critical_path < incumbent.critical_path;
    }
    if (candidate.added_edges.size() != incumbent.added_edges.size()) {
        return candidate.added_edges.size() < incumbent.added_edges.size();
    }
    int candidate_overshoot = std::abs(candidate.cover.chain_count - target_chain_count);
    int incumbent_overshoot = std::abs(incumbent.cover.chain_count - target_chain_count);
    if (candidate_overshoot != incumbent_overshoot) {
        return candidate_overshoot < incumbent_overshoot;
    }
    return edgeSetSignature(candidate.added_edges) < edgeSetSignature(incumbent.added_edges);
}

bool isBetterBeamState(
    const AugmentationSearchState& a,
    const AugmentationSearchState& b,
    int target_chain_count) {
    int a_gap = std::max(0, a.cover.chain_count - target_chain_count);
    int b_gap = std::max(0, b.cover.chain_count - target_chain_count);
    if (a_gap != b_gap) {
        return a_gap < b_gap;
    }
    if (a.critical_path != b.critical_path) {
        return a.critical_path < b.critical_path;
    }
    if (a.added_edges.size() != b.added_edges.size()) {
        return a.added_edges.size() < b.added_edges.size();
    }
    if (a.cover.chain_count != b.cover.chain_count) {
        return a.cover.chain_count < b.cover.chain_count;
    }
    return edgeSetSignature(a.added_edges) < edgeSetSignature(b.added_edges);
}

void writeVertexArray(
    std::ostream& out,
    const Dag& dag,
    const ChainCoverResult& result,
    int base_indent) {
    int n = dag.size();
    indent(out, base_indent);
    out << "\"vertices\": [\n";
    for (int v = 0; v < n; ++v) {
        std::string name = jsonEscape(dag.label(v));
        std::string label = jsonEscape(
            "v" + std::to_string(v) + ": " + dag.label(v) + " / C" +
            std::to_string(result.chain_id[v] + 1) + "[" + std::to_string(result.position[v]) + "]");
        indent(out, base_indent + 2);
        out << "{\"id\": " << v
            << ", \"name\": \"" << name << "\""
            << ", \"label\": \"" << label << "\""
            << ", \"chain\": " << result.chain_id[v]
            << ", \"position\": " << result.position[v] << "}";
        out << (v + 1 == n ? "\n" : ",\n");
    }
    indent(out, base_indent);
    out << "]";
}

void writeEdgeArray(
    std::ostream& out,
    const Dag& dag,
    const std::vector<Edge>& added_edges,
    int base_indent) {
    indent(out, base_indent);
    out << "\"edges\": [\n";
    const std::vector<Edge>& edges = dag.edges();
    for (int i = 0; i < static_cast<int>(edges.size()); ++i) {
        bool added = edgeInList(added_edges, edges[i].from, edges[i].to);
        indent(out, base_indent + 2);
        out << "{\"from\": " << edges[i].from
            << ", \"to\": " << edges[i].to
            << ", \"added\": " << (added ? "true" : "false") << "}";
        out << (i + 1 == static_cast<int>(edges.size()) ? "\n" : ",\n");
    }
    indent(out, base_indent);
    out << "]";
}

void writeChainsArray(std::ostream& out, const ChainCoverResult& result, int base_indent) {
    indent(out, base_indent);
    out << "\"chains\": [\n";
    for (int c = 0; c < static_cast<int>(result.chains.size()); ++c) {
        indent(out, base_indent + 2);
        out << "{\"id\": " << c << ", \"vertices\": [";
        for (int i = 0; i < static_cast<int>(result.chains[c].size()); ++i) {
            if (i > 0) {
                out << ", ";
            }
            out << result.chains[c][i];
        }
        out << "]}";
        out << (c + 1 == static_cast<int>(result.chains.size()) ? "\n" : ",\n");
    }
    indent(out, base_indent);
    out << "]";
}

void writeChainEdgeArray(
    std::ostream& out,
    const Dag& dag,
    const ChainCoverResult& result,
    const std::vector<Edge>& added_edges,
    int base_indent) {
    int n = dag.size();
    indent(out, base_indent);
    out << "\"chain_edges\": [\n";
    bool first = true;
    for (int u = 0; u < n; ++u) {
        int v = result.successor[u];
        if (v == -1) {
            continue;
        }
        if (!first) {
            out << ",\n";
        }
        first = false;
        bool direct = hasOriginalEdge(dag, u, v);
        bool added = edgeInList(added_edges, u, v);
        indent(out, base_indent + 2);
        out << "{\"from\": " << u
            << ", \"to\": " << v
            << ", \"chain\": " << result.chain_id[u]
            << ", \"original_edge\": " << (direct ? "true" : "false")
            << ", \"added_edge\": " << (added ? "true" : "false")
            << "}";
    }
    if (!first) {
        out << "\n";
    }
    indent(out, base_indent);
    out << "]";
}

void writeAddedEdgesArray(std::ostream& out, const std::vector<Edge>& added_edges, int base_indent) {
    indent(out, base_indent);
    out << "\"added_edges\": [\n";
    for (int i = 0; i < static_cast<int>(added_edges.size()); ++i) {
        indent(out, base_indent + 2);
        out << "{\"from\": " << added_edges[i].from << ", \"to\": " << added_edges[i].to << "}";
        out << (i + 1 == static_cast<int>(added_edges.size()) ? "\n" : ",\n");
    }
    indent(out, base_indent);
    out << "]";
}

}  // namespace

Reachability::Reachability(int n)
    : n_(n), words_((n + 63) / 64), rows_(n, std::vector<std::uint64_t>(words_, 0)) {
    if (n < 0) {
        throw std::invalid_argument("reachability size must be non-negative");
    }
}

int Reachability::size() const {
    return n_;
}

void Reachability::set(int from, int to) {
    checkVertex(from);
    checkVertex(to);
    rows_[from][to / 64] |= (1ULL << (to % 64));
}

bool Reachability::get(int from, int to) const {
    checkVertex(from);
    checkVertex(to);
    return (rows_[from][to / 64] >> (to % 64)) & 1ULL;
}

void Reachability::mergeRow(int target, int source) {
    checkVertex(target);
    checkVertex(source);
    for (int i = 0; i < words_; ++i) {
        rows_[target][i] |= rows_[source][i];
    }
}

void Reachability::checkVertex(int v) const {
    if (v < 0 || v >= n_) {
        throw std::out_of_range("vertex index is out of range");
    }
}

Reachability transitiveClosure(const Dag& dag) {
    int n = dag.size();
    Reachability reach(n);
    const auto& adj = dag.adjacency();
    std::vector<int> order = dag.topologicalOrder();

    for (auto it = order.rbegin(); it != order.rend(); ++it) {
        int u = *it;
        for (int v : adj[u]) {
            reach.set(u, v);
            reach.mergeRow(u, v);
        }
    }
    return reach;
}

ChainCoverResult minimumChainCover(const Dag& dag) {
    Reachability reach = transitiveClosure(dag);
    std::vector<std::vector<int>> bipartite = buildReachabilityBipartiteGraph(reach);
    Matching matching = hopcroftKarp(bipartite);

    int n = dag.size();
    ChainCoverResult result;
    result.matching_size = matching.size;
    result.chain_count = n - matching.size;
    result.chain_id.assign(n, -1);
    result.position.assign(n, -1);
    result.successor = matching.left_to_right;
    result.predecessor = matching.right_to_left;

    std::vector<char> used(n, false);
    for (int start = 0; start < n; ++start) {
        if (result.predecessor[start] != -1) {
            continue;
        }

        std::vector<int> chain;
        int current = start;
        while (current != -1) {
            if (used[current]) {
                throw std::logic_error("matching produced a repeated vertex while recovering chains");
            }
            used[current] = true;
            chain.push_back(current);
            current = result.successor[current];
        }
        result.chains.push_back(chain);
    }

    if (static_cast<int>(result.chains.size()) != result.chain_count) {
        throw std::logic_error("recovered chain count does not match n - matching_size");
    }

    for (int c = 0; c < static_cast<int>(result.chains.size()); ++c) {
        for (int i = 0; i < static_cast<int>(result.chains[c].size()); ++i) {
            int v = result.chains[c][i];
            result.chain_id[v] = c;
            result.position[v] = i;
        }
    }

    if (!isValidChainCover(dag, reach, result)) {
        throw std::logic_error("internal error: invalid chain cover");
    }
    return result;
}

int criticalPathLength(const Dag& dag) {
    int n = dag.size();
    if (n == 0) {
        return 0;
    }

    std::vector<int> order = dag.topologicalOrder();
    std::vector<int> dp(n, 1);
    int best = 1;
    for (int u : order) {
        best = std::max(best, dp[u]);
        for (int v : dag.adjacency()[u]) {
            dp[v] = std::max(dp[v], dp[u] + 1);
        }
    }
    return best;
}

EdgeAugmentationResult augmentEdgesForTargetChainCover(
    const Dag& dag,
    int target_chain_count,
    int beam_width) {
    int n = dag.size();
    if (target_chain_count < 1) {
        throw std::invalid_argument("target chain count must be positive");
    }
    if (beam_width < 1) {
        throw std::invalid_argument("beam width must be positive");
    }

    ChainCoverResult initial_cover = minimumChainCover(dag);
    int initial_critical_path = criticalPathLength(dag);

    EdgeAugmentationResult output;
    output.target_chain_count = target_chain_count;
    output.original_critical_path = initial_critical_path;

    if (initial_cover.chain_count <= target_chain_count) {
        output.target_reached = true;
        output.augmented_critical_path = initial_critical_path;
        output.augmented_dag = dag;
        output.augmented_cover = initial_cover;
        return output;
    }

    AugmentationSearchState initial_state;
    initial_state.dag = dag;
    initial_state.cover = initial_cover;
    initial_state.critical_path = initial_critical_path;

    std::vector<AugmentationSearchState> beam = {initial_state};
    bool found_solution = false;
    AugmentationSearchState best_solution;
    int deficit = initial_cover.chain_count - target_chain_count;
    int max_depth = std::min(n * std::max(1, n - 1), std::max(deficit, deficit * 4 + 2));

    for (int depth = 0; depth < max_depth && !beam.empty(); ++depth) {
        std::vector<AugmentationSearchState> next_beam;
        std::set<std::string> seen_edge_sets;

        for (const AugmentationSearchState& state : beam) {
            Reachability reach = transitiveClosure(state.dag);
            for (int from = 0; from < n; ++from) {
                for (int to = 0; to < n; ++to) {
                    if (from == to || reach.get(from, to) || reach.get(to, from)) {
                        continue;
                    }

                    Dag candidate_dag = state.dag;
                    candidate_dag.addEdge(from, to);
                    ChainCoverResult candidate_cover = minimumChainCover(candidate_dag);
                    if (candidate_cover.chain_count > state.cover.chain_count) {
                        continue;
                    }

                    AugmentationSearchState candidate;
                    candidate.dag = candidate_dag;
                    candidate.cover = candidate_cover;
                    candidate.critical_path = criticalPathLength(candidate_dag);
                    candidate.added_edges = state.added_edges;
                    candidate.added_edges.push_back({from, to});

                    if (candidate.cover.chain_count <= target_chain_count) {
                        if (!found_solution ||
                            isBetterSolution(candidate, best_solution, target_chain_count)) {
                            best_solution = candidate;
                            found_solution = true;
                        }
                        continue;
                    }

                    std::string signature = edgeSetSignature(candidate.added_edges);
                    if (seen_edge_sets.insert(signature).second) {
                        next_beam.push_back(candidate);
                    }
                }
            }
        }

        std::sort(next_beam.begin(), next_beam.end(), [&](const auto& a, const auto& b) {
            return isBetterBeamState(a, b, target_chain_count);
        });
        if (static_cast<int>(next_beam.size()) > beam_width) {
            next_beam.resize(beam_width);
        }
        beam = next_beam;

        if (found_solution &&
            best_solution.cover.chain_count == target_chain_count &&
            best_solution.critical_path == initial_critical_path) {
            break;
        }
    }

    if (!found_solution) {
        throw std::logic_error("failed to find edge additions that reach the target chain count");
    }

    output.target_reached = best_solution.cover.chain_count <= target_chain_count;
    output.augmented_critical_path = best_solution.critical_path;
    output.augmented_dag = best_solution.dag;
    output.augmented_cover = best_solution.cover;
    output.added_edges = best_solution.added_edges;
    return output;
}

bool isValidChainCover(const Dag& dag, const Reachability& reach, const ChainCoverResult& result) {
    int n = dag.size();
    if (reach.size() != n) {
        return false;
    }
    if (result.chain_count != static_cast<int>(result.chains.size())) {
        return false;
    }
    if (result.chain_id.size() != static_cast<std::size_t>(n) ||
        result.position.size() != static_cast<std::size_t>(n) ||
        result.successor.size() != static_cast<std::size_t>(n) ||
        result.predecessor.size() != static_cast<std::size_t>(n)) {
        return false;
    }

    std::vector<int> seen(n, 0);
    for (int c = 0; c < static_cast<int>(result.chains.size()); ++c) {
        const std::vector<int>& chain = result.chains[c];
        for (int i = 0; i < static_cast<int>(chain.size()); ++i) {
            int v = chain[i];
            if (v < 0 || v >= n) {
                return false;
            }
            ++seen[v];
            if (result.chain_id[v] != c || result.position[v] != i) {
                return false;
            }
            if (i + 1 < static_cast<int>(chain.size())) {
                int next = chain[i + 1];
                if (!reach.get(v, next)) {
                    return false;
                }
                if (result.successor[v] != next || result.predecessor[next] != v) {
                    return false;
                }
            }
        }
    }

    for (int v = 0; v < n; ++v) {
        if (seen[v] != 1) {
            return false;
        }
    }
    return true;
}

int maximumAntichainBruteforce(const Reachability& reach) {
    int n = reach.size();
    if (n > 24) {
        throw std::invalid_argument("bruteforce maximum antichain check requires n <= 24");
    }

    std::vector<std::uint64_t> conflict(n, 0);
    for (int u = 0; u < n; ++u) {
        for (int v = 0; v < n; ++v) {
            if (u != v && (reach.get(u, v) || reach.get(v, u))) {
                conflict[u] |= (1ULL << v);
            }
        }
    }

    int best = 0;
    std::uint64_t limit = 1ULL << n;
    for (std::uint64_t mask = 0; mask < limit; ++mask) {
        int size = popcount64(mask);
        if (size <= best) {
            continue;
        }

        bool ok = true;
        for (int u = 0; u < n && ok; ++u) {
            if (((mask >> u) & 1ULL) == 0) {
                continue;
            }
            std::uint64_t later = mask & ~((1ULL << (u + 1)) - 1ULL);
            if ((later & conflict[u]) != 0) {
                ok = false;
            }
        }
        if (ok) {
            best = size;
        }
    }
    return best;
}

void writeLabeledDagJson(
    std::ostream& out,
    const Dag& dag,
    const ChainCoverResult& result,
    const EdgeAugmentationResult* augmentation) {
    int n = dag.size();
    out << "{\n";
    indent(out, 2);
    out << "\"format\": \"minimum_chain_cover_labeled_dag_v1\",\n";
    indent(out, 2);
    out << "\"n\": " << n << ",\n";
    indent(out, 2);
    out << "\"m\": " << dag.edgeCount() << ",\n";
    indent(out, 2);
    out << "\"minimum_chain_count\": " << result.chain_count << ",\n";
    indent(out, 2);
    out << "\"matching_size\": " << result.matching_size << ",\n";

    writeVertexArray(out, dag, result, 2);
    out << ",\n";
    writeEdgeArray(out, dag, {}, 2);
    out << ",\n";
    writeChainsArray(out, result, 2);
    out << ",\n";
    writeChainEdgeArray(out, dag, result, {}, 2);

    if (augmentation != nullptr) {
        out << ",\n";
        indent(out, 2);
        out << "\"augmentation\": {\n";
        indent(out, 4);
        out << "\"target_chain_count\": " << augmentation->target_chain_count << ",\n";
        indent(out, 4);
        out << "\"target_reached\": " << (augmentation->target_reached ? "true" : "false") << ",\n";
        indent(out, 4);
        out << "\"added_edge_count\": " << augmentation->added_edges.size() << ",\n";
        indent(out, 4);
        out << "\"original_critical_path\": " << augmentation->original_critical_path << ",\n";
        indent(out, 4);
        out << "\"augmented_critical_path\": " << augmentation->augmented_critical_path << ",\n";
        indent(out, 4);
        out << "\"n\": " << augmentation->augmented_dag.size() << ",\n";
        indent(out, 4);
        out << "\"m\": " << augmentation->augmented_dag.edgeCount() << ",\n";
        indent(out, 4);
        out << "\"minimum_chain_count\": " << augmentation->augmented_cover.chain_count << ",\n";
        indent(out, 4);
        out << "\"matching_size\": " << augmentation->augmented_cover.matching_size << ",\n";
        writeAddedEdgesArray(out, augmentation->added_edges, 4);
        out << ",\n";
        writeVertexArray(out, augmentation->augmented_dag, augmentation->augmented_cover, 4);
        out << ",\n";
        writeEdgeArray(out, augmentation->augmented_dag, augmentation->added_edges, 4);
        out << ",\n";
        writeChainsArray(out, augmentation->augmented_cover, 4);
        out << ",\n";
        writeChainEdgeArray(
            out,
            augmentation->augmented_dag,
            augmentation->augmented_cover,
            augmentation->added_edges,
            4);
        out << "\n";
        indent(out, 2);
        out << "}\n";
    } else {
        out << "\n";
    }
    out << "}\n";
}

}  // namespace mcc
