#pragma once

#include "min_chain_cover/dag.h"

#include <cstdint>
#include <iosfwd>
#include <vector>

namespace mcc {

class Reachability {
public:
    explicit Reachability(int n = 0);

    int size() const;
    void set(int from, int to);
    bool get(int from, int to) const;
    void mergeRow(int target, int source);

private:
    void checkVertex(int v) const;

    int n_;
    int words_;
    std::vector<std::vector<std::uint64_t>> rows_;
};

struct ChainCoverResult {
    int matching_size = 0;
    int chain_count = 0;
    std::vector<std::vector<int>> chains;
    std::vector<int> chain_id;
    std::vector<int> position;
    std::vector<int> successor;
    std::vector<int> predecessor;
};

struct EdgeAugmentationResult {
    int target_chain_count = 0;
    bool target_reached = false;
    int original_critical_path = 0;
    int augmented_critical_path = 0;
    Dag augmented_dag;
    ChainCoverResult augmented_cover;
    std::vector<Edge> added_edges;
};

Reachability transitiveClosure(const Dag& dag);
ChainCoverResult minimumChainCover(const Dag& dag);
int criticalPathLength(const Dag& dag);
EdgeAugmentationResult augmentEdgesForTargetChainCover(
    const Dag& dag,
    int target_chain_count,
    int beam_width = 128);

bool isValidChainCover(const Dag& dag, const Reachability& reach, const ChainCoverResult& result);
int maximumAntichainBruteforce(const Reachability& reach);

void writeLabeledDagJson(
    std::ostream& out,
    const Dag& dag,
    const ChainCoverResult& result,
    const EdgeAugmentationResult* augmentation = nullptr);

}  // namespace mcc
