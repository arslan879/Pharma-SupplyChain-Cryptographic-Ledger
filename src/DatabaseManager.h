#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H

#include "Product.h"
#include "User.h"
#include <libpq-fe.h>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct TimelineEntry {
    int blockId;
    std::string boxSerialCode;
    std::string medicineName;
    std::string batchNumber;
    std::string stageName;
    std::string actionDetails;
    std::string organizationName;
    std::string locationCity;
    std::string timestamp;
    std::string previousHash;
    std::string currentHash;
};

struct StripVerificationResult {
    int boxId;
    std::string boxSerialCode;
    std::string medicineName;
    std::string batchNumber;
    std::string currentStatus;
    std::string verifiedTimestamp;
};

struct AuditEntry {
    int blockId;
    int boxId;
    std::string stageName;
    std::string integrityStatus;
};

struct CitySalesStat {
    std::string city;
    std::string medicineName;
    int boxesSold;
    int verifiedStrips;
    int cityRank;
};

struct AnchorRecord {
    int boxId;
    int blockId;
    std::string currentHash;
};

class DatabaseManager {
private:
    PGconn* conn;
    std::string anchorFilePath;
    std::map<int, AnchorRecord> anchorMap;

    void loadAnchors();
    void saveAnchors() const;
    void updateAnchor(int boxId, int blockId, const std::string& currentHash);
    void checkResultOrThrow(PGresult* res, ExecStatusType expectedStatus) const;

public:
    explicit DatabaseManager(const std::string& connInfo,
                             const std::string& anchorFile = "checkpoint_anchors.dat");
    ~DatabaseManager();

    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    bool isConnected() const;

    // 1. Authentication & RBAC
    // 1. Authentication & RBAC
    std::unique_ptr<User> authenticateUser(const std::string& username,
                                           const std::string& role,
                                           const std::string& rawPassword);

    // 2. Manufacturer Operations
    int getManufacturerIdForUser(int userId);
    std::vector<Product> getProductsByManufacturer(int manufacturerId);
    int createProduct(int manufacturerId, const std::string& medicineName,
                      int dosageMg, int shelfLifeMonths);
    int createBoxWithGenesisBlock(int productId, int actorUserId,
                                  const std::string& batchNumber,
                                  const std::string& boxSerialCode,
                                  int stripCount,
                                  const std::string& manufacturedDate,
                                  const std::string& expiryDate,
                                  const std::string& actionDetails,
                                  std::vector<std::string>& outGeneratedStrips,
                                  std::string& outGenesisHash);

    // 3. Warehouse / Transporter / Pharmacy Operations
    int getBoxIdBySerial(const std::string& boxSerialCode, std::string& outCurrentStatus);
    std::string getLatestBlockHash(int boxId);
    std::vector<std::string> getWarehouseZonesForUser(int userId);
    int appendSupplyChainBlock(int boxId, int actorUserId,
                               const std::string& stageName,
                               const std::string& actionDetails,
                               std::string& outNewHash);

    // 4. Public Explorer & Analytics
    StripVerificationResult verifyStripAndGetBox(const std::string& stripSerialCode);
    void logVerificationAttempt(const std::string& stripSerialCode,
                                const std::string& result);
    bool linkBoxToLot(const std::string& boxSerialCode,
                      const std::string& lotNumber);
    std::vector<TimelineEntry> getTimelineByBoxSerial(const std::string& boxSerialCode);
    std::vector<TimelineEntry> getTimelineByBlockHash(const std::string& blockHash);
    bool auditBoxIntegrity(const std::string& boxSerialCode,
                           std::vector<AuditEntry>& outEntries,
                           std::string& outAnchorStatus);
    std::vector<CitySalesStat> getCityMedicineSalesAnalytics();
};

#endif