#include "min_chain_cover/chain_cover.h"
#include "min_chain_cover/dag.h"

#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct Case {
    std::string name;
    mcc::Dag dag;
    int expected_chain_count;
};

mcc::Dag makeChain(int n) {
    mcc::Dag dag(n);
    for (int i = 0; i + 1 < n; ++i) {
        dag.addEdge(i, i + 1);
    }
    return dag;
}

mcc::Dag makeDiamond() {
    mcc::Dag dag(4);
    dag.addEdge(0, 1);
    dag.addEdge(0, 2);
    dag.addEdge(1, 3);
    dag.addEdge(2, 3);
    return dag;
}

mcc::Dag makeTwoChains() {
    mcc::Dag dag(6);
    dag.addEdge(0, 1);
    dag.addEdge(1, 2);
    dag.addEdge(3, 4);
    dag.addEdge(4, 5);
    return dag;
}

mcc::Dag makeGreedyCounterexample() {
    mcc::Dag dag(4);
    dag.addEdge(0, 1);
    dag.addEdge(0, 3);
    dag.addEdge(2, 3);
    return dag;
}

mcc::Dag makeLayered() {
    mcc::Dag dag(8);
    for (int u : {0, 1, 2}) {
        for (int v : {3, 4}) {
            dag.addEdge(u, v);
        }
    }
    for (int u : {3, 4}) {
        for (int v : {5, 6, 7}) {
            dag.addEdge(u, v);
        }
    }
    return dag;
}

void verifyCase(const std::string& name, const mcc::Dag& dag, int expected_chain_count) {
    mcc::Reachability reach = mcc::transitiveClosure(dag);
    mcc::ChainCoverResult result = mcc::minimumChainCover(dag);
    if (!mcc::isValidChainCover(dag, reach, result)) {
        throw std::logic_error(name + ": invalid chain cover");
    }
    if (result.chain_count != expected_chain_count) {
        throw std::logic_error(
            name + ": expected " + std::to_string(expected_chain_count) + " chains, got " +
            std::to_string(result.chain_count));
    }
    if (dag.size() <= 24) {
        int width = mcc::maximumAntichainBruteforce(reach);
        if (width != result.chain_count) {
            throw std::logic_error(
                name + ": Dilworth check failed, width=" + std::to_string(width) +
                " chains=" + std::to_string(result.chain_count));
        }
    }
}

void verifyRandomCases(int iterations, int max_n, unsigned long long seed) {
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int> n_dist(1, max_n);
    std::uniform_real_distribution<double> p_dist(0.0, 0.8);

    for (int i = 0; i < iterations; ++i) {
        int n = n_dist(rng);
        double p = p_dist(rng);
        mcc::Dag dag = mcc::generateRandomDag(n, p, rng());
        mcc::Reachability reach = mcc::transitiveClosure(dag);
        mcc::ChainCoverResult result = mcc::minimumChainCover(dag);
        if (!mcc::isValidChainCover(dag, reach, result)) {
            throw std::logic_error("random-" + std::to_string(i) + ": invalid chain cover");
        }
        int width = mcc::maximumAntichainBruteforce(reach);
        if (width != result.chain_count) {
            throw std::logic_error(
                "random-" + std::to_string(i) + ": Dilworth check failed, width=" +
                std::to_string(width) + " chains=" + std::to_string(result.chain_count));
        }
    }
}

void verifyLabelParsing() {
    std::istringstream input(
        "# label 0 ld r1, [a]\n"
        "# label 1 add r2, r1, one\n"
        "2 1\n"
        "0 1\n");
    mcc::Dag dag = mcc::readDagEdgeList(input);
    if (dag.label(0) != "ld r1, [a]" || dag.label(1) != "add r2, r1, one") {
        throw std::logic_error("label parsing failed");
    }
    verifyCase("label-parsing", dag, 1);
}

void verifyAugmentation() {
    mcc::Dag dag = makeLayered();
    mcc::ChainCoverResult original_cover = mcc::minimumChainCover(dag);
    mcc::EdgeAugmentationResult augmentation = mcc::augmentEdgesForTargetChainCover(dag, 2);
    mcc::Reachability augmented_reach = mcc::transitiveClosure(augmentation.augmented_dag);

    if (!augmentation.target_reached) {
        throw std::logic_error("augmentation did not report target reached");
    }
    if (original_cover.chain_count != 3 || augmentation.augmented_cover.chain_count > 2) {
        throw std::logic_error("augmentation did not reduce the chain cover to the requested target");
    }
    if (augmentation.added_edges.empty()) {
        throw std::logic_error("augmentation did not add any edge");
    }
    if (!augmentation.augmented_dag.isAcyclic()) {
        throw std::logic_error("augmentation created a cycle");
    }
    if (!mcc::isValidChainCover(
            augmentation.augmented_dag,
            augmented_reach,
            augmentation.augmented_cover)) {
        throw std::logic_error("augmentation returned an invalid chain cover");
    }
    if (augmentation.augmented_critical_path < augmentation.original_critical_path) {
        throw std::logic_error("critical path unexpectedly decreased after adding edges");
    }
}

}  // namespace

int main() {
    try {
        std::vector<Case> cases;
        cases.push_back({"single", mcc::Dag(1), 1});
        cases.push_back({"empty-5", mcc::Dag(5), 5});
        cases.push_back({"chain-6", makeChain(6), 1});
        cases.push_back({"diamond", makeDiamond(), 2});
        cases.push_back({"two-chains", makeTwoChains(), 2});
        cases.push_back({"greedy-counterexample", makeGreedyCounterexample(), 2});
        cases.push_back({"three-layers", makeLayered(), 3});

        for (const Case& test_case : cases) {
            verifyCase(test_case.name, test_case.dag, test_case.expected_chain_count);
        }
        verifyLabelParsing();
        verifyAugmentation();
        verifyRandomCases(1000, 18, 20260622ULL);

        std::cout << "all minimum chain cover tests passed\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "test failure: " << ex.what() << "\n";
        return 1;
    }
}
