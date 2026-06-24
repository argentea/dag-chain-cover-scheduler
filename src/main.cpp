#include "min_chain_cover/chain_cover.h"
#include "min_chain_cover/dag.h"

#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

struct Options {
    std::string input_path;
    std::string output_path;
    int target_chain_count = 8;
    bool show_help = false;
};

void printHelp(std::ostream& out) {
    out << "Minimum chain cover for a DAG\n"
        << "\n"
        << "Input edge-list format:\n"
        << "  n m\n"
        << "  u0 v0\n"
        << "  ...\n"
        << "\n"
        << "Usage:\n"
        << "  min_chain_cover --input graph.txt --output labeled.json [--target-chains K]\n"
        << "  min_chain_cover --target-chains 8 < graph.txt > labeled.json\n";
}

int parseInt(const std::string& value, const std::string& flag) {
    try {
        std::size_t used = 0;
        int parsed = std::stoi(value, &used);
        if (used != value.size()) {
            throw std::invalid_argument("trailing input");
        }
        return parsed;
    } catch (const std::exception&) {
        throw std::invalid_argument("invalid integer for " + flag + ": " + value);
    }
}

Options parseOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            options.show_help = true;
        } else if (arg == "--input" || arg == "-i") {
            if (i + 1 >= argc) {
                throw std::invalid_argument("missing value for " + arg);
            }
            options.input_path = argv[++i];
        } else if (arg == "--output" || arg == "-o") {
            if (i + 1 >= argc) {
                throw std::invalid_argument("missing value for " + arg);
            }
            options.output_path = argv[++i];
        } else if (arg == "--target-chains" || arg == "-k") {
            if (i + 1 >= argc) {
                throw std::invalid_argument("missing value for " + arg);
            }
            options.target_chain_count = parseInt(argv[++i], arg);
        } else {
            throw std::invalid_argument("unknown argument: " + arg);
        }
    }
    return options;
}

mcc::Dag readInputDag(const std::string& path) {
    if (path.empty()) {
        return mcc::readDagEdgeList(std::cin);
    }

    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("failed to open input file: " + path);
    }
    return mcc::readDagEdgeList(file);
}

void writeOutputJson(
    const std::string& path,
    const mcc::Dag& dag,
    const mcc::ChainCoverResult& result,
    const mcc::EdgeAugmentationResult& augmentation) {
    if (path.empty()) {
        mcc::writeLabeledDagJson(std::cout, dag, result, &augmentation);
        return;
    }

    std::ofstream file(path);
    if (!file) {
        throw std::runtime_error("failed to open output file: " + path);
    }
    mcc::writeLabeledDagJson(file, dag, result, &augmentation);
}

}  // namespace

int main(int argc, char** argv) {
    try {
        Options options = parseOptions(argc, argv);
        if (options.show_help) {
            printHelp(std::cout);
            return 0;
        }

        mcc::Dag dag = readInputDag(options.input_path);
        mcc::ChainCoverResult result = mcc::minimumChainCover(dag);
        mcc::EdgeAugmentationResult augmentation =
            mcc::augmentEdgesForTargetChainCover(dag, options.target_chain_count);
        writeOutputJson(options.output_path, dag, result, augmentation);
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << "\n\n";
        printHelp(std::cerr);
        return 1;
    }
}
