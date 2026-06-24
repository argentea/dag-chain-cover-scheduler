#pragma once

#include <iosfwd>
#include <string>
#include <utility>
#include <vector>

namespace mcc {

struct Edge {
    int from = 0;
    int to = 0;
};

class Dag {
public:
    explicit Dag(int n = 0);

    int size() const;
    int edgeCount() const;

    void addEdge(int from, int to);
    void setLabel(int vertex, const std::string& label);
    const std::string& label(int vertex) const;

    const std::vector<std::vector<int>>& adjacency() const;
    const std::vector<Edge>& edges() const;
    const std::vector<std::string>& labels() const;

    std::vector<int> topologicalOrder() const;
    bool isAcyclic() const;

private:
    void checkVertex(int v) const;

    int n_;
    std::vector<std::vector<int>> adj_;
    std::vector<Edge> edges_;
    std::vector<std::string> labels_;
};

Dag readDagEdgeList(std::istream& in);
void writeDagEdgeList(std::ostream& out, const Dag& dag);

Dag generateRandomDag(int n, double edge_probability, unsigned long long seed);

}  // namespace mcc
