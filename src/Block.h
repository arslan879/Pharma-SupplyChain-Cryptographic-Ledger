#ifndef BLOCK_H
#define BLOCK_H

#include <string>

class Block {
private:
    int blockId;
    int boxId;
    int actorUserId;
    std::string stageName;
    std::string actionDetails;
    std::string timestamp;
    std::string previousHash;
    std::string currentHash;

public:
    Block(int blockId, int boxId, int actorUserId,
          const std::string& stageName,
          const std::string& actionDetails,
          const std::string& timestamp,
          const std::string& previousHash);

    std::string buildHashPayload() const;
    std::string calculateHash() const;
    bool isValid() const;

    // Getters
    int getBlockId() const;
    int getBoxId() const;
    int getActorUserId() const;
    std::string getStageName() const;
    std::string getActionDetails() const;
    std::string getTimestamp() const;
    std::string getPreviousHash() const;
    std::string getCurrentHash() const;

    // Used exclusively in tamper-detection unit tests
    void setActionDetailsForTamperTest(const std::string& tamperedDetails);
};

#endif