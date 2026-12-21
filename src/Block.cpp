#include "Block.h"
#include "SHA256.h"

Block::Block(int blockId, int boxId, int actorUserId,
             const std::string& stageName,
             const std::string& actionDetails,
             const std::string& timestamp,
             const std::string& previousHash)
    : blockId(blockId), boxId(boxId), actorUserId(actorUserId),
      stageName(stageName), actionDetails(actionDetails),
      timestamp(timestamp), previousHash(previousHash) {
    currentHash = calculateHash();
}

std::string Block::buildHashPayload() const {
    return std::to_string(boxId) + stageName + actionDetails + previousHash;
}

std::string Block::calculateHash() const {
    return SHA256::hashString(buildHashPayload());
}

bool Block::isValid() const {
    return currentHash == calculateHash();
}

int Block::getBlockId() const { return blockId; }
int Block::getBoxId() const { return boxId; }
int Block::getActorUserId() const { return actorUserId; }
std::string Block::getStageName() const { return stageName; }
std::string Block::getActionDetails() const { return actionDetails; }
std::string Block::getTimestamp() const { return timestamp; }
std::string Block::getPreviousHash() const { return previousHash; }
std::string Block::getCurrentHash() const { return currentHash; }

void Block::setActionDetailsForTamperTest(const std::string& tamperedDetails) {
    actionDetails = tamperedDetails;
}