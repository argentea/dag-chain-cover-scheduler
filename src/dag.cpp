#include "min_chain_cover/dag.h"

#include <algorithm>
#include <cctype>
#include <istream>
#include <queue>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>

namespace mcc {
namespace {

std::string trim(const std::string& text) {
    std::size_t first = 0;
    while (first < text.size() && std::isspace(static_cast<unsigned char>(text[first]))) {
        ++first;
    }
    std::size_t last = text.size();
    while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1]))) {
        --last;
    }
    return text.substr(first, last - first);
}

bool parseLabelComment(const std::string& line, int& vertex, std::string& label) {
    std::string trimmed = trim(line);
    if (trimmed.empty() || trimmed[0] != '#') {
        return false;
    }

    std::string body = trim(trimmed.substr(1));
    const std::string keyword = "label";
    if (body.rfind(keyword, 0) != 0) {
        return false;
    }
    if (body.size() > keyword.size() &&
        !std::isspace(static_cast<unsigned char>(body[keyword.size()]))) {
        return false;
    }

    std::istringstream input(body.substr(keyword.size()));
    if (!(input >> vertex)) {
        throw std::invalid_argument("label comment must be: # label <vertex> <text>");
    }
    std::string rest;
    std::getline(input, rest);
    label = trim(rest);
    if (label.empty()) {
        throw std::invalid_argument("label text cannot be empty");
    }
    return true;
}

}  // namespace

Dag::Dag(int n) : n_(n), adj_(n), labels_(n) {
    if (n < 0) {
        throw std::invalid_argument("number of vertices must be non-negative");
    }
    for (int v = 0; v < n_; ++v) {
        labels_[v] = "v" + std::to_string(v);
    }
}

int Dag::size() const {
    return n_;
}

int Dag::edgeCount() const {
    return static_cast<int>(edges_.size());
}

void Dag::addEdge(int from, int to) {
    checkVertex(from);
    checkVertex(to);
    if (from == to) {
        throw std::invalid_argument("self loops are not allowed in a DAG");
    }
    adj_[from].push_back(to);
    edges_.push_back({from, to});
}

void Dag::setLabel(int vertex, const std::string& label) {
    checkVertex(vertex);
    labels_[vertex] = label;
}

const std::string& Dag::label(int vertex) const {
    checkVertex(vertex);
    return labels_[vertex];
}

const std::vector<std::vector<int>>& Dag::adjacency() const {
    return adj_;
}

const std::vector<Edge>& Dag::edges() const {
    return edges_;
}

const std::vector<std::string>& Dag::labels() const {
    return labels_;
}

std::vector<int> Dag::topologicalOrder() const {
    std::vector<int> indegree(n_, 0);
    for (const Edge& edge : edges_) {
        ++indegree[edge.to];
    }

    std::queue<int> q;
    for (int v = 0; v < n_; ++v) {
        if (indegree[v] == 0) {
            q.push(v);
        }
    }

    std::vector<int> order;
    order.reserve(n_);
    while (!q.empty()) {
        int u = q.front();
        q.pop();
        order.push_back(u);
        for (int v : adj_[u]) {
            --indegree[v];
            if (indegree[v] == 0) {
                q.push(v);
            }
        }
    }

    if (static_cast<int>(order.size()) != n_) {
        throw std::invalid_argument("input graph is not acyclic");
    }
    return order;
}

bool Dag::isAcyclic() const {
    try {
        (void)topologicalOrder();
        return true;
    } catch (const std::invalid_argument&) {
        return false;
    }
}

void Dag::checkVertex(int v) const {
    if (v < 0 || v >= n_) {
        throw std::out_of_range("vertex index is out of range");
    }
}

Dag readDagEdgeList(std::istream& in) {
    std::vector<int> values;
    std::vector<std::pair<int, std::string>> labels;
    std::string line;
    while (std::getline(in, line)) {
        int labeled_vertex = -1;
        std::string label;
        if (parseLabelComment(line, labeled_vertex, label)) {
            labels.emplace_back(labeled_vertex, label);
            continue;
        }
        std::size_t comment = line.find('#');
        if (comment != std::string::npos) {
            line.erase(comment);
        }
        std::istringstream row(line);
        int value = 0;
        while (row >> value) {
            values.push_back(value);
        }
    }

    if (values.size() < 2) {
        throw std::invalid_argument("edge-list input must start with: n m");
    }
    int n = values[0];
    int m = values[1];
    if (n < 0 || m < 0) {
        throw std::invalid_argument("n and m must be non-negative");
    }
    if (static_cast<int>(values.size()) != 2 + 2 * m) {
        throw std::invalid_argument("edge-list input does not contain exactly m edges");
    }

    Dag dag(n);
    for (const auto& [vertex, label] : labels) {
        dag.setLabel(vertex, label);
    }
    for (int i = 0; i < m; ++i) {
        dag.addEdge(values[2 + 2 * i], values[3 + 2 * i]);
    }
    (void)dag.topologicalOrder();
    return dag;
}

void writeDagEdgeList(std::ostream& out, const Dag& dag) {
    for (int v = 0; v < dag.size(); ++v) {
        out << "# label " << v << " " << dag.label(v) << "\n";
    }
    out << dag.size() << " " << dag.edgeCount() << "\n";
    for (const Edge& edge : dag.edges()) {
        out << edge.from << " " << edge.to << "\n";
    }
}

Dag generateRandomDag(int n, double edge_probability, unsigned long long seed) {
    if (n < 0) {
        throw std::invalid_argument("number of vertices must be non-negative");
    }
    if (edge_probability < 0.0 || edge_probability > 1.0) {
        throw std::invalid_argument("edge probability must be in [0, 1]");
    }

    std::mt19937_64 rng(seed);
    std::vector<int> order(n);
    for (int i = 0; i < n; ++i) {
        order[i] = i;
    }
    std::shuffle(order.begin(), order.end(), rng);

    std::bernoulli_distribution choose(edge_probability);
    Dag dag(n);
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            if (choose(rng)) {
                dag.addEdge(order[i], order[j]);
            }
        }
    }
    return dag;
}

}  // namespace mcc
