#include "LedgerChain.h"
#include "ChainIntegrityException.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

LedgerChain::LedgerChain(const std::string& anchorFile)
    : anchorFilePath(anchorFile) {
    loadAnchorsFromFile();
}

void LedgerChain::loadAnchorsFromFile() {
    anchorReceipts.clear();
    std::ifstream inFile(anchorFilePath);
    if (!inFile.is_open()) {
        return; // File will be created on first addBlock()
    }

    std::string line;
    while (std::getline(inFile, line)) {
        if (line.empty()) {
            continue;
        }
        std::istringstream iss(line);
        std::string boxStr, blockStr, hashStr;
        if (std::getline(iss, boxStr, '|') &&
            std::getline(iss, blockStr, '|') &&
            std::getline(iss, hashStr)) {
            int boxId = std::stoi(boxStr);
            int blockId = std::stoi(blockStr);
            anchorReceipts[boxId] = AnchorReceipt{blockId, hashStr};
        }
    }
}

void LedgerChain::saveAnchorsToFile() const {
    std::ofstream outFile(anchorFilePath, std::ios::trunc);
    if (!outFile.is_open()) {
        throw std::runtime_error("Failed to open anchor receipt file: " + anchorFilePath);
    }
    for (const auto& entry : anchorReceipts) {
        outFile << entry.first << "|"
                << entry.second.blockId << "|"
                << entry.second.expectedTailHash << "\n";
    }
}

void LedgerChain::updateAnchorForBox(int boxId, int blockId, const std::string& currentHash) {
    anchorReceipts[boxId] = AnchorReceipt{blockId, currentHash};
    saveAnchorsToFile();
}

std::string LedgerChain::getLatestHashForBox(int boxId) const {
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        if (it->getBoxId() == boxId) {
            return it->getCurrentHash();
        }
    }
    return std::string(64, '0');
}

void LedgerChain::addBlock(int boxId, int actorUserId,
                           const std::string& stageName,
                           const std::string& actionDetails,
                           const std::string& timestamp) {
    int nextBlockId = static_cast<int>(chain.size()) + 1;
    std::string prevHash = getLatestHashForBox(boxId);

    Block newBlock(nextBlockId, boxId, actorUserId, stageName,
                   actionDetails, timestamp, prevHash);
    chain.push_back(newBlock);
    updateAnchorForBox(boxId, nextBlockId, newBlock.getCurrentHash());
}

void LedgerChain::loadExistingBlock(const Block& block) {
    chain.push_back(block);
}

bool LedgerChain::verifyChainIntegrity() const {
    const std::string genesisHash(64, '0');
    std::map<int, const Block*> latestBlockPerBox;

    for (std::size_t i = 0; i < chain.size(); ++i) {
        const Block& current = chain[i];

        // Layer 1: Verify intra-block payload matches stored current_hash
        if (!current.isValid()) {
            throw ChainIntegrityException(
                current.getBlockId(),
                current.getBoxId(),
                "TAMPER ALARM: Block #" + std::to_string(current.getBlockId()) +
                " data was altered (SHA-256 mismatch)."
            );
        }

        // Layer 2: Verify previous_hash links to immediate predecessor of same boxId
        std::string expectedPrevHash = genesisHash;
        for (std::size_t j = i; j > 0; --j) {
            if (chain[j - 1].getBoxId() == current.getBoxId()) {
                expectedPrevHash = chain[j - 1].getCurrentHash();
                break;
            }
        }

        if (current.getPreviousHash() != expectedPrevHash) {
            throw ChainIntegrityException(
                current.getBlockId(),
                current.getBoxId(),
                "CHAIN BROKEN: Block #" + std::to_string(current.getBlockId()) +
                " previous_hash does not match prior block."
            );
        }

        latestBlockPerBox[current.getBoxId()] = &current;
    }

    // Layer 3: Verify tail block for each box against external checkpoint_anchors.dat
    for (const auto& pair : latestBlockPerBox) {
        int boxId = pair.first;
        const Block* tailBlock = pair.second;

        auto anchorIt = anchorReceipts.find(boxId);
        if (anchorIt != anchorReceipts.end()) {
            if (tailBlock->getBlockId() != anchorIt->second.blockId ||
                tailBlock->getCurrentHash() != anchorIt->second.expectedTailHash) {
                throw ChainIntegrityException(
                    tailBlock->getBlockId(),
                    boxId,
                    "TAIL-BLOCK TAMPER ALARM: Latest Block #" +
                    std::to_string(tailBlock->getBlockId()) +
                    " for Box ID " + std::to_string(boxId) +
                    " does not match external checkpoint receipt!"
                );
            }
        }
    }

    return true;
}

std::vector<Block> LedgerChain::getHistoryByBoxId(int boxId) const {
    std::vector<Block> history;
    for (const Block& block : chain) {
        if (block.getBoxId() == boxId) {
            history.push_back(block);
        }
    }
    return history;
}

std::size_t LedgerChain::getTotalBlocks() const {
    return chain.size();
}

void LedgerChain::simulateTamperOnBlock(int blockId, const std::string& fakeDetails) {
    for (Block& block : chain) {
        if (block.getBlockId() == blockId) {
            block.setActionDetailsForTamperTest(fakeDetails);
            return;
        }
    }
    throw std::out_of_range("Block ID not found: " + std::to_string(blockId));
}

void LedgerChain::simulateTailRehashAttack(int blockId, const std::string& fakeDetails) {
    for (Block& block : chain) {
        if (block.getBlockId() == blockId) {
            // Attacker replaces the block with a freshly re-hashed block without updating external anchor
            Block forgedBlock(block.getBlockId(), block.getBoxId(), block.getActorUserId(),
                              block.getStageName(), fakeDetails, block.getTimestamp(),
                              block.getPreviousHash());
            block = forgedBlock;
            return;
        }
    }
    throw std::out_of_range("Block ID not found: " + std::to_string(blockId));
}