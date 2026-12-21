#ifndef CHAIN_INTEGRITY_EXCEPTION_H
#define CHAIN_INTEGRITY_EXCEPTION_H

#include <stdexcept>
#include <string>

class ChainIntegrityException : public std::runtime_error {
private:
    int brokenBlockId;
    int affectedBoxId;

public:
    ChainIntegrityException(int blockId, int boxId, const std::string& message)
        : std::runtime_error(message), brokenBlockId(blockId), affectedBoxId(boxId) {}

    int getBrokenBlockId() const { return brokenBlockId; }
    int getAffectedBoxId() const { return affectedBoxId; }
};

#endif