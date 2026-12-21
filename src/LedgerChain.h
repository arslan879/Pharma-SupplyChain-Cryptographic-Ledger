#ifndef LEDGER_CHAIN_H
#define LEDGER_CHAIN_H

#include "Block.h"
#include <map>
#include <string>
#include <vector>

struct AnchorReceipt {
    int blockId;
    std::string expectedTailHash;
};

class LedgerChain {
private:
    std::vector<Block> chain;
    std::string anchorFilePath;
    std::map<int, AnchorReceipt> anchorReceipts;

    void loadAnchorsFromFile();
    void saveAnchorsToFile() const;
    void updateAnchorForBox(int boxId, int blockId, const std::string& currentHash);

public:
    explicit LedgerChain(const std::string& anchorFile = "checkpoint_anchors.dat");

    void addBlock(int boxId, int actorUserId,
                  const std::string& stageName,
                  const std::string& actionDetails,
                  const std::string& timestamp);

    // Loads an existing block fetched from PostgreSQL without re-writing its anchor
    void loadExistingBlock(const Block& block);

    bool verifyChainIntegrity() const;
    std::vector<Block> getHistoryByBoxId(int boxId) const;
    std::string getLatestHashForBox(int boxId) const;
    std::size_t getTotalBlocks() const;

    // Simulates Case 1 (data edit) and Case 2/3 (full tail re-hash) tamper attacks
    void simulateTamperOnBlock(int blockId, const std::string& fakeDetails);
    void simulateTailRehashAttack(int blockId, const std::string& fakeDetails);
};

#endif