#include "DatabaseManager.h"
#include "Block.h"
#include "MedicineBox.h"
#include "SHA256.h"
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <iostream>

DatabaseManager::DatabaseManager(const std::string& connInfo, const std::string& anchorFile)
    : conn(nullptr), anchorFilePath(anchorFile) {
    conn = PQconnectdb(connInfo.c_str());
    if (PQstatus(conn) != CONNECTION_OK) {
        std::string errMsg = PQerrorMessage(conn);
        PQfinish(conn);
        conn = nullptr;
        throw std::runtime_error("PostgreSQL connection failed: " + errMsg);
    }
    loadAnchors();
}

DatabaseManager::~DatabaseManager() {
    if (conn != nullptr) {
        PQfinish(conn);
        conn = nullptr;
    }
}

bool DatabaseManager::isConnected() const {
    return conn != nullptr && PQstatus(conn) == CONNECTION_OK;
}

void DatabaseManager::loadAnchors() {
    anchorMap.clear();
    std::ifstream inFile(anchorFilePath);
    if (!inFile.is_open()) {
        return;
    }

    std::string line;
    while (std::getline(inFile, line)) {
        if (line.empty()) {
            continue;
        }
        std::stringstream ss(line);
        std::string boxStr;
        std::string blockStr;
        std::string hashStr;

        if (std::getline(ss, boxStr, '|') &&
            std::getline(ss, blockStr, '|') &&
            std::getline(ss, hashStr, '|')) {
            AnchorRecord rec;
            rec.boxId = std::stoi(boxStr);
            rec.blockId = std::stoi(blockStr);
            rec.currentHash = hashStr;
            anchorMap[rec.boxId] = rec;
        }
    }
}

void DatabaseManager::saveAnchors() const {
    std::ofstream outFile(anchorFilePath, std::ios::trunc);
    if (!outFile.is_open()) {
        throw std::runtime_error("Failed to write external checkpoint file: " + anchorFilePath);
    }
    for (const auto& pair : anchorMap) {
        outFile << pair.second.boxId << "|"
                << pair.second.blockId << "|"
                << pair.second.currentHash << "\n";
    }
}

void DatabaseManager::updateAnchor(int boxId, int blockId, const std::string& currentHash) {
    AnchorRecord rec{boxId, blockId, currentHash};
    anchorMap[boxId] = rec;
    saveAnchors();
}

void DatabaseManager::checkResultOrThrow(PGresult* res, ExecStatusType expectedStatus) const {
    if (res == nullptr) {
        throw std::runtime_error("PostgreSQL returned a null result.");
    }
    if (PQresultStatus(res) != expectedStatus) {
        std::string errMsg = PQresultErrorMessage(res);
        PQclear(res);
        throw std::runtime_error(errMsg);
    }
}

std::unique_ptr<User> DatabaseManager::authenticateUser(const std::string& username,
                                                        const std::string& role,
                                                        const std::string& rawPassword) {
    std::string hashedPassword = SHA256::hashString(rawPassword);

    std::cout << "  Computed C++ SHA-256 Hash: " << hashedPassword << "\n";

    const char* authQuery =
        "SELECT user_id, role FROM System_Users "
        "WHERE username = $1 AND role = $2 AND password_hash = $3;";
    const char* authParams[3] = {
        username.c_str(),
        role.c_str(),
        hashedPassword.c_str()
    };

    PGresult* res = PQexecParams(conn, authQuery, 3, nullptr, authParams, nullptr, nullptr, 0);
    checkResultOrThrow(res, PGRES_TUPLES_OK);

    if (PQntuples(res) == 0) {
        PQclear(res);
        return nullptr;
    }

    int userId = std::stoi(PQgetvalue(res, 0, 0));
    std::string confirmedRole = PQgetvalue(res, 0, 1);
    PQclear(res);

    std::string userIdStr = std::to_string(userId);
    const char* idParam[1] = {userIdStr.c_str()};

    if (confirmedRole == "MANUFACTURER") {
        const char* sql = "SELECT factory_name, city FROM Manufacturers WHERE user_id = $1::int;";
        PGresult* mRes = PQexecParams(conn, sql, 1, nullptr, idParam, nullptr, nullptr, 0);
        checkResultOrThrow(mRes, PGRES_TUPLES_OK);
        std::string factory = (PQntuples(mRes) > 0) ? PQgetvalue(mRes, 0, 0) : "Registered Factory";
        std::string city = (PQntuples(mRes) > 0) ? PQgetvalue(mRes, 0, 1) : "Unknown";
        PQclear(mRes);
        return std::make_unique<ManufacturerUser>(userId, username, factory, city);
    }

    if (confirmedRole == "WAREHOUSE") {
        const char* sql = "SELECT warehouse_name, city FROM Warehouses WHERE user_id = $1::int;";
        PGresult* wRes = PQexecParams(conn, sql, 1, nullptr, idParam, nullptr, nullptr, 0);
        checkResultOrThrow(wRes, PGRES_TUPLES_OK);
        std::string whName = (PQntuples(wRes) > 0) ? PQgetvalue(wRes, 0, 0) : "Regional Warehouse";
        std::string city = (PQntuples(wRes) > 0) ? PQgetvalue(wRes, 0, 1) : "Unknown";
        PQclear(wRes);
        return std::make_unique<WarehouseUser>(userId, username, whName, city);
    }

    if (confirmedRole == "PHARMACY") {
        const char* sql = "SELECT pharmacy_name, city FROM Pharmacies WHERE user_id = $1::int;";
        PGresult* pRes = PQexecParams(conn, sql, 1, nullptr, idParam, nullptr, nullptr, 0);
        checkResultOrThrow(pRes, PGRES_TUPLES_OK);
        std::string phName = (PQntuples(pRes) > 0) ? PQgetvalue(pRes, 0, 0) : "Retail Pharmacy";
        std::string city = (PQntuples(pRes) > 0) ? PQgetvalue(pRes, 0, 1) : "Unknown";
        PQclear(pRes);
        return std::make_unique<PharmacyUser>(userId, username, phName, city);
    }

    return std::make_unique<TransporterUser>(userId, username, "Cold-Chain Logistics Fleet");
}

int DatabaseManager::getManufacturerIdForUser(int userId) {
    std::string userIdStr = std::to_string(userId);
    const char* params[1] = {userIdStr.c_str()};
    const char* sql = "SELECT manufacturer_id FROM Manufacturers WHERE user_id = $1::int;";

    PGresult* res = PQexecParams(conn, sql, 1, nullptr, params, nullptr, nullptr, 0);
    checkResultOrThrow(res, PGRES_TUPLES_OK);

    if (PQntuples(res) == 0) {
        PQclear(res);
        throw std::runtime_error("No manufacturer profile linked to this user account.");
    }

    int mfgId = std::stoi(PQgetvalue(res, 0, 0));
    PQclear(res);
    return mfgId;

}

std::vector<Product> DatabaseManager::getProductsByManufacturer(int manufacturerId) {
    std::string mfgStr = std::to_string(manufacturerId);
    const char* params[1] = {mfgStr.c_str()};
    const char* sql =
        "SELECT product_id, manufacturer_id, medicine_name, dosage_mg, shelf_life_months "
        "FROM Products WHERE manufacturer_id = $1::int ORDER BY product_id;";

    PGresult* res = PQexecParams(conn, sql, 1, nullptr, params, nullptr, nullptr, 0);
    checkResultOrThrow(res, PGRES_TUPLES_OK);

    std::vector<Product> products;
    int rows = PQntuples(res);
    for (int i = 0; i < rows; ++i) {
        products.emplace_back(
            std::stoi(PQgetvalue(res, i, 0)),
            std::stoi(PQgetvalue(res, i, 1)),
            PQgetvalue(res, i, 2),
            std::stoi(PQgetvalue(res, i, 3)),
            std::stoi(PQgetvalue(res, i, 4))
        );
    }
    PQclear(res);
    return products;
}

int DatabaseManager::createProduct(int manufacturerId, const std::string& medicineName,
                                   int dosageMg, int shelfLifeMonths) {
    std::string mfgStr = std::to_string(manufacturerId);
    std::string dosageStr = std::to_string(dosageMg);
    std::string shelfStr = std::to_string(shelfLifeMonths);

    const char* params[4] = {
        mfgStr.c_str(), medicineName.c_str(), dosageStr.c_str(), shelfStr.c_str()
    };
    const char* sql =
        "INSERT INTO Products (manufacturer_id, medicine_name, dosage_mg, shelf_life_months) "
        "VALUES ($1::int, $2, $3::int, $4::int) RETURNING product_id;";

    PGresult* res = PQexecParams(conn, sql, 4, nullptr, params, nullptr, nullptr, 0);
    checkResultOrThrow(res, PGRES_TUPLES_OK);

    int productId = std::stoi(PQgetvalue(res, 0, 0));
    PQclear(res);
    return productId;
}

int DatabaseManager::createBoxWithGenesisBlock(int productId, int actorUserId,
                                               const std::string& batchNumber,
                                               const std::string& boxSerialCode,
                                               int stripCount,
                                               const std::string& manufacturedDate,
                                               const std::string& expiryDate,
                                               const std::string& actionDetails,
                                               std::vector<std::string>& outGeneratedStrips,
                                               std::string& outGenesisHash) {
    PGresult* txBegin = PQexec(conn, "BEGIN;");
    checkResultOrThrow(txBegin, PGRES_COMMAND_OK);
    PQclear(txBegin);

    try {
        // 1. Insert master row into Medicine_Boxes
        std::string prodStr = std::to_string(productId);
        std::string stripCountStr = std::to_string(stripCount);
        const char* boxParams[6] = {
            prodStr.c_str(),
            batchNumber.c_str(),
            boxSerialCode.c_str(),
            stripCountStr.c_str(),
            manufacturedDate.c_str(),
            expiryDate.c_str()
        };

        const char* boxSql =
            "INSERT INTO Medicine_Boxes "
            "(product_id, batch_number, box_serial_code, strip_count, manufactured_date, expiry_date) "
            "VALUES ($1::int, $2, $3, $4::int, $5::date, $6::date) RETURNING box_id;";

        PGresult* boxRes = PQexecParams(conn, boxSql, 6, nullptr, boxParams, nullptr, nullptr, 0);
        checkResultOrThrow(boxRes, PGRES_TUPLES_OK);
        int boxId = std::stoi(PQgetvalue(boxRes, 0, 0));
        PQclear(boxRes);

        // 2. Construct MedicineBox OOP object to dynamically generate child strip serials
        MedicineBox boxObj(boxId, productId, batchNumber, boxSerialCode,
                           stripCount, manufacturedDate, expiryDate);
        outGeneratedStrips = boxObj.getStripSerials();

        std::string boxIdStr = std::to_string(boxId);
        const char* stripSql =
            "INSERT INTO Strip_Serials (box_id, strip_serial_code) VALUES ($1::int, $2);";

        for (const std::string& stripCode : outGeneratedStrips) {
            const char* stripParams[2] = {boxIdStr.c_str(), stripCode.c_str()};
            PGresult* stripRes = PQexecParams(conn, stripSql, 2, nullptr, stripParams, nullptr, nullptr, 0);
            checkResultOrThrow(stripRes, PGRES_COMMAND_OK);
            PQclear(stripRes);
        }

        // 3. Construct Genesis Block in C++ (previous_hash = 64 zeros)
        std::string genesisPrevHash(64, '0');
        Block genesisBlock(0, boxId, actorUserId, "MANUFACTURED",
                           actionDetails, manufacturedDate, genesisPrevHash);
        outGenesisHash = genesisBlock.getCurrentHash();

        std::string actorStr = std::to_string(actorUserId);
        const char* blockParams[6] = {
            boxIdStr.c_str(),
            actorStr.c_str(),
            "MANUFACTURED",
            actionDetails.c_str(),
            genesisPrevHash.c_str(),
            outGenesisHash.c_str()
        };

        const char* blockSql =
            "INSERT INTO Ledger_Blocks "
            "(box_id, actor_user_id, stage_name, action_details, previous_hash, current_hash) "
            "VALUES ($1::int, $2::int, $3, $4, $5, $6) RETURNING block_id;";

        PGresult* blkRes = PQexecParams(conn, blockSql, 6, nullptr, blockParams, nullptr, nullptr, 0);
        checkResultOrThrow(blkRes, PGRES_TUPLES_OK);
        int blockId = std::stoi(PQgetvalue(blkRes, 0, 0));
        PQclear(blkRes);

        PGresult* txCommit = PQexec(conn, "COMMIT;");
        checkResultOrThrow(txCommit, PGRES_COMMAND_OK);
        PQclear(txCommit);

        // 4. Record external tail-block anchor in checkpoint_anchors.dat
        updateAnchor(boxId, blockId, outGenesisHash);
        return boxId;
    } catch (...) {
        PGresult* txRollback = PQexec(conn, "ROLLBACK;");
        if (txRollback != nullptr) {
            PQclear(txRollback);
        }
        throw;
    }
}

int DatabaseManager::getBoxIdBySerial(const std::string& boxSerialCode, std::string& outCurrentStatus) {
    const char* params[1] = {boxSerialCode.c_str()};
    const char* sql = "SELECT box_id, current_status FROM Medicine_Boxes WHERE box_serial_code = $1;";

    PGresult* res = PQexecParams(conn, sql, 1, nullptr, params, nullptr, nullptr, 0);
    checkResultOrThrow(res, PGRES_TUPLES_OK);

    if (PQntuples(res) == 0) {
        PQclear(res);
        throw std::runtime_error("Box serial code not found: " + boxSerialCode);
    }

    int boxId = std::stoi(PQgetvalue(res, 0, 0));
    outCurrentStatus = PQgetvalue(res, 0, 1);
    PQclear(res);
    return boxId;
}

std::string DatabaseManager::getLatestBlockHash(int boxId) {
    std::string boxIdStr = std::to_string(boxId);
    const char* params[1] = {boxIdStr.c_str()};
    const char* sql =
        "SELECT current_hash FROM Ledger_Blocks WHERE box_id = $1::int ORDER BY block_id DESC LIMIT 1;";

    PGresult* res = PQexecParams(conn, sql, 1, nullptr, params, nullptr, nullptr, 0);
    checkResultOrThrow(res, PGRES_TUPLES_OK);

    std::string latestHash(64, '0');
    if (PQntuples(res) > 0) {
        latestHash = PQgetvalue(res, 0, 0);
    }
    PQclear(res);
    return latestHash;
}

std::vector<std::string> DatabaseManager::getWarehouseZonesForUser(int userId) {
    std::string userIdStr = std::to_string(userId);
    const char* params[1] = {userIdStr.c_str()};
    const char* sql =
        "SELECT wz.zone_code, wz.zone_type, wz.capacity_boxes "
        "FROM Warehouse_Zones wz "
        "JOIN Warehouses w ON wz.warehouse_id = w.warehouse_id "
        "WHERE w.user_id = $1::int ORDER BY wz.zone_code;";

    PGresult* res = PQexecParams(conn, sql, 1, nullptr, params, nullptr, nullptr, 0);
    checkResultOrThrow(res, PGRES_TUPLES_OK);

    std::vector<std::string> zones;
    int rows = PQntuples(res);
    for (int i = 0; i < rows; ++i) {
        std::string info = std::string(PQgetvalue(res, i, 0)) + " (" +
                           PQgetvalue(res, i, 1) + ", Cap: " +
                           PQgetvalue(res, i, 2) + " boxes)";
        zones.push_back(info);
    }
    PQclear(res);
    return zones;
}

int DatabaseManager::appendSupplyChainBlock(int boxId, int actorUserId,
                                            const std::string& stageName,
                                            const std::string& actionDetails,
                                            std::string& outNewHash) {
    // Stage-order enforcement. Legal order only:
    // MANUFACTURED -> IN_TRANSIT -> WAREHOUSE_STORED -> AT_PHARMACY -> SOLD
    // SOLD is terminal: a sold box can never get another block, so the
    // same box serial can never be recorded SOLD twice.
    {
        std::string boxIdStr = std::to_string(boxId);
        const char* stageParams[1] = {boxIdStr.c_str()};
        const char* stageSql =
            "SELECT stage_name FROM Ledger_Blocks WHERE box_id = $1::int "
            "ORDER BY block_id DESC LIMIT 1;";
        PGresult* stageRes = PQexecParams(conn, stageSql, 1, nullptr,
                                          stageParams, nullptr, nullptr, 0);
        checkResultOrThrow(stageRes, PGRES_TUPLES_OK);
        std::string currentStage;
        if (PQntuples(stageRes) > 0) {
            currentStage = PQgetvalue(stageRes, 0, 0);
        }
        PQclear(stageRes);

        std::string expectedStage;
        if (currentStage.empty()) {
            expectedStage = "MANUFACTURED";
        } else if (currentStage == "MANUFACTURED") {
            expectedStage = "IN_TRANSIT";
        } else if (currentStage == "IN_TRANSIT") {
            expectedStage = "WAREHOUSE_STORED";
        } else if (currentStage == "WAREHOUSE_STORED") {
            expectedStage = "AT_PHARMACY";
        } else if (currentStage == "AT_PHARMACY") {
            expectedStage = "SOLD";
        } else {
            expectedStage = "";  // SOLD: terminal, nothing may follow.
        }

        if (stageName != expectedStage) {
            throw std::runtime_error(
                "STAGE ORDER ERROR: Box is already " +
                (currentStage.empty() ? std::string("(no blocks yet)") : currentStage) +
                ", so the next stage must be " +
                (expectedStage.empty() ? std::string("(none - already SOLD, no further record allowed)")
                                       : expectedStage) +
                ", not " + stageName + ". Block not saved.");
        }
    }

    std::string prevHash = getLatestBlockHash(boxId);

    Block nextBlock(0, boxId, actorUserId, stageName, actionDetails, "", prevHash);
    outNewHash = nextBlock.getCurrentHash();

    std::string boxIdStr = std::to_string(boxId);
    std::string actorStr = std::to_string(actorUserId);
    const char* params[6] = {
        boxIdStr.c_str(),
        actorStr.c_str(),
        stageName.c_str(),
        actionDetails.c_str(),
        prevHash.c_str(),
        outNewHash.c_str()
    };

    const char* sql =
        "INSERT INTO Ledger_Blocks "
        "(box_id, actor_user_id, stage_name, action_details, previous_hash, current_hash) "
        "VALUES ($1::int, $2::int, $3, $4, $5, $6) RETURNING block_id;";

    PGresult* res = PQexecParams(conn, sql, 6, nullptr, params, nullptr, nullptr, 0);
    checkResultOrThrow(res, PGRES_TUPLES_OK);

    int newBlockId = std::stoi(PQgetvalue(res, 0, 0));
    PQclear(res);

    updateAnchor(boxId, newBlockId, outNewHash);
    return newBlockId;
}

void DatabaseManager::logVerificationAttempt(const std::string& stripSerialCode,
                                             const std::string& result) {
    const char* params[2] = {stripSerialCode.c_str(), result.c_str()};
    const char* sql =
        "INSERT INTO Verification_Attempts (strip_serial_code, pharmacy_id, result) "
        "SELECT $1, ph.pharmacy_id, $2 "
        "FROM Strip_Serials ss "
        "LEFT JOIN Ledger_Blocks lb ON lb.box_id = ss.box_id AND lb.stage_name = 'AT_PHARMACY' "
        "LEFT JOIN Pharmacies ph ON ph.user_id = lb.actor_user_id "
        "WHERE ss.strip_serial_code = $1 "
        "LIMIT 1;";
    PGresult* res = PQexecParams(conn, sql, 2, nullptr, params, nullptr, nullptr, 0);
    bool inserted = (PQresultStatus(res) == PGRES_COMMAND_OK && std::string(PQcmdTuples(res)) != "0");
    PQclear(res);
    if (!inserted) {
        const char* sql2 =
            "INSERT INTO Verification_Attempts (strip_serial_code, pharmacy_id, result) "
            "VALUES ($1, NULL, $2);";
        PGresult* res2 = PQexecParams(conn, sql2, 2, nullptr, params, nullptr, nullptr, 0);
        PQclear(res2);
    }
}

bool DatabaseManager::linkBoxToLot(const std::string& boxSerialCode,
                                   const std::string& lotNumber) {
    const char* params[2] = {boxSerialCode.c_str(), lotNumber.c_str()};
    const char* sql =
        "INSERT INTO Box_Material_Lots (box_id, lot_id) "
        "SELECT mb.box_id, rml.lot_id "
        "FROM Medicine_Boxes mb, Raw_Material_Lots rml "
        "WHERE mb.box_serial_code = $1 AND rml.lot_number = $2 "
        "ON CONFLICT DO NOTHING;";
    PGresult* res = PQexecParams(conn, sql, 2, nullptr, params, nullptr, nullptr, 0);
    bool ok = (PQresultStatus(res) == PGRES_COMMAND_OK);
    PQclear(res);
    return ok;
}

StripVerificationResult DatabaseManager::verifyStripAndGetBox(const std::string& stripSerialCode) {
    const char* params[1] = {stripSerialCode.c_str()};
    const char* sql =
        "SELECT box_id, box_serial_code, medicine_name, batch_number, current_status, verified_timestamp "
        "FROM fn_verify_strip_and_get_box($1);";

    PGresult* res = PQexecParams(conn, sql, 1, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK) {
        std::string errMsg = PQresultErrorMessage(res);
        PQclear(res);
        if (errMsg.find("COUNTERFEIT ALERT") != std::string::npos) {
            logVerificationAttempt(stripSerialCode, "DUPLICATE");
            throw std::runtime_error("Alert! Box strip is already sold at this pharmacy only");
        }
        if (errMsg.find("INVALID SERIAL") != std::string::npos) {
            logVerificationAttempt(stripSerialCode, "INVALID");
            throw std::runtime_error("Invalid strip serial code.");
        }
        throw std::runtime_error(errMsg);
    }
    if (PQntuples(res) == 0) {
        PQclear(res);
        logVerificationAttempt(stripSerialCode, "INVALID");
        throw std::runtime_error("Strip serial not found.");
    }
    StripVerificationResult result;
    result.boxId = std::stoi(PQgetvalue(res, 0, 0));
    result.boxSerialCode = PQgetvalue(res, 0, 1);
    result.medicineName = PQgetvalue(res, 0, 2);
    result.batchNumber = PQgetvalue(res, 0, 3);
    result.currentStatus = PQgetvalue(res, 0, 4);
    result.verifiedTimestamp = PQgetvalue(res, 0, 5);
    PQclear(res);
    logVerificationAttempt(stripSerialCode, "GENUINE");
    return result;
}

std::vector<TimelineEntry> DatabaseManager::getTimelineByBoxSerial(const std::string& boxSerialCode) {
    const char* params[1] = {boxSerialCode.c_str()};
    const char* sql =
        "SELECT block_id, box_serial_code, medicine_name, batch_number, stage_name, "
        "action_details, organization_name, location_city, block_timestamp, previous_hash, current_hash "
        "FROM vw_public_box_timeline WHERE box_serial_code = $1 ORDER BY block_id;";

    PGresult* res = PQexecParams(conn, sql, 1, nullptr, params, nullptr, nullptr, 0);
    checkResultOrThrow(res, PGRES_TUPLES_OK);

    std::vector<TimelineEntry> timeline;
    int rows = PQntuples(res);
    for (int i = 0; i < rows; ++i) {
        TimelineEntry entry;
        entry.blockId = std::stoi(PQgetvalue(res, i, 0));
        entry.boxSerialCode = PQgetvalue(res, i, 1);
        entry.medicineName = PQgetvalue(res, i, 2);
        entry.batchNumber = PQgetvalue(res, i, 3);
        entry.stageName = PQgetvalue(res, i, 4);
        entry.actionDetails = PQgetvalue(res, i, 5);
        entry.organizationName = PQgetvalue(res, i, 6);
        entry.locationCity = PQgetvalue(res, i, 7);
        entry.timestamp = PQgetvalue(res, i, 8);
        entry.previousHash = PQgetvalue(res, i, 9);
        entry.currentHash = PQgetvalue(res, i, 10);
        timeline.push_back(entry);
    }
    PQclear(res);
    return timeline;
}

std::vector<TimelineEntry> DatabaseManager::getTimelineByBlockHash(const std::string& blockHash) {
    const char* params[1] = {blockHash.c_str()};
    const char* sql =
        "SELECT block_id, box_serial_code, medicine_name, batch_number, stage_name, "
        "action_details, organization_name, location_city, block_timestamp, previous_hash, current_hash "
        "FROM vw_public_box_timeline "
        "WHERE box_serial_code = ("
        "    SELECT box_serial_code FROM vw_public_box_timeline WHERE current_hash = $1 LIMIT 1"
        ") ORDER BY block_id;";

    PGresult* res = PQexecParams(conn, sql, 1, nullptr, params, nullptr, nullptr, 0);
    checkResultOrThrow(res, PGRES_TUPLES_OK);

    std::vector<TimelineEntry> timeline;
    int rows = PQntuples(res);
    for (int i = 0; i < rows; ++i) {
        TimelineEntry entry;
        entry.blockId = std::stoi(PQgetvalue(res, i, 0));
        entry.boxSerialCode = PQgetvalue(res, i, 1);
        entry.medicineName = PQgetvalue(res, i, 2);
        entry.batchNumber = PQgetvalue(res, i, 3);
        entry.stageName = PQgetvalue(res, i, 4);
        entry.actionDetails = PQgetvalue(res, i, 5);
        entry.organizationName = PQgetvalue(res, i, 6);
        entry.locationCity = PQgetvalue(res, i, 7);
        entry.timestamp = PQgetvalue(res, i, 8);
        entry.previousHash = PQgetvalue(res, i, 9);
        entry.currentHash = PQgetvalue(res, i, 10);
        timeline.push_back(entry);
    }
    PQclear(res);
    return timeline;
}

bool DatabaseManager::auditBoxIntegrity(const std::string& boxSerialCode,
                                        std::vector<AuditEntry>& outEntries,
                                        std::string& outAnchorStatus) {
    outEntries.clear();
    std::string dummyStatus;
    int boxId = getBoxIdBySerial(boxSerialCode, dummyStatus);

    std::string boxIdStr = std::to_string(boxId);
    const char* params[1] = {boxIdStr.c_str()};
    const char* sql =
        "SELECT block_id, box_id, stage_name, integrity_status "
        "FROM fn_audit_ledger_integrity($1::int);";

    PGresult* res = PQexecParams(conn, sql, 1, nullptr, params, nullptr, nullptr, 0);
    checkResultOrThrow(res, PGRES_TUPLES_OK);

    bool allValid = true;
    int rows = PQntuples(res);
    for (int i = 0; i < rows; ++i) {
        AuditEntry entry;
        entry.blockId = std::stoi(PQgetvalue(res, i, 0));
        entry.boxId = std::stoi(PQgetvalue(res, i, 1));
        entry.stageName = PQgetvalue(res, i, 2);
        entry.integrityStatus = PQgetvalue(res, i, 3);
        if (entry.integrityStatus != "VERIFIED OK") {
            allValid = false;
        }
        outEntries.push_back(entry);
    }
    PQclear(res);

    // Cross-check latest DB block against external checkpoint_anchors.dat (tail-block witness)
    loadAnchors();
    const char* tailSql =
        "SELECT block_id, current_hash FROM Ledger_Blocks WHERE box_id = $1::int ORDER BY block_id DESC LIMIT 1;";
    PGresult* tailRes = PQexecParams(conn, tailSql, 1, nullptr, params, nullptr, nullptr, 0);
    checkResultOrThrow(tailRes, PGRES_TUPLES_OK);

    if (PQntuples(tailRes) > 0) {
        int dbTailBlockId = std::stoi(PQgetvalue(tailRes, 0, 0));
        std::string dbTailHash = PQgetvalue(tailRes, 0, 1);

        auto it = anchorMap.find(boxId);
        if (it != anchorMap.end()) {
            if (it->second.blockId != dbTailBlockId || it->second.currentHash != dbTailHash) {
                allValid = false;
                outAnchorStatus =
                    "TAIL-BLOCK TAMPER ALARM: Database latest block (#" + std::to_string(dbTailBlockId) +
                    ") does not match external checkpoint_anchors.dat receipt (#" +
                    std::to_string(it->second.blockId) + ")!";
            } else {
                outAnchorStatus =
                    "EXTERNAL ANCHOR VERIFIED OK: Tail block #" + std::to_string(dbTailBlockId) +
                    " matches checkpoint_anchors.dat.";
            }
        } else {
            outAnchorStatus =
                "NO EXTERNAL ANCHOR (Pre-seeded Box): In-database SHA-256 chain checked.";
        }
    }
    PQclear(tailRes);

    return allValid;
}

std::vector<CitySalesStat> DatabaseManager::getCityMedicineSalesAnalytics() {
    const char* sql =
        "SELECT city, medicine_name, boxes_sold, customer_verified_strips, "
        "RANK() OVER (PARTITION BY city ORDER BY boxes_sold DESC) AS city_rank "
        "FROM vw_city_medicine_sales ORDER BY city, city_rank;";

    PGresult* res = PQexec(conn, sql);
    checkResultOrThrow(res, PGRES_TUPLES_OK);

    std::vector<CitySalesStat> stats;
    int rows = PQntuples(res);
    for (int i = 0; i < rows; ++i) {
        CitySalesStat stat;
        stat.city = PQgetvalue(res, i, 0);
        stat.medicineName = PQgetvalue(res, i, 1);
        stat.boxesSold = std::stoi(PQgetvalue(res, i, 2));
        stat.verifiedStrips = std::stoi(PQgetvalue(res, i, 3));
        stat.cityRank = std::stoi(PQgetvalue(res, i, 4));
        stats.push_back(stat);
    }
    PQclear(res);
    return stats;
}