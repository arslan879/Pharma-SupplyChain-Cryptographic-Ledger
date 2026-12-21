#include "CLIController.h"
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>

CLIController::CLIController(DatabaseManager& dbManager, LedgerChain& ledger)
    : db(dbManager), sessionLedger(ledger) {}

int CLIController::readIntPrompt(const std::string& prompt) {
    int value = 0;
    while (true) {
        std::cout << prompt;
        if (std::cin >> value) {
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            return value;
        }
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "  [!] Invalid number. Please try again.\n";
    }
}

std::string CLIController::readLinePrompt(const std::string& prompt) {
    std::cout << prompt;
    std::string input;
    std::getline(std::cin, input);
    return input;
}

void CLIController::printTimeline(const std::vector<TimelineEntry>& timeline) const {
    if (timeline.empty()) {
        std::cout << "  [!] No ledger records found.\n";
        return;
    }

    std::cout << "\n====================================================================\n";
    std::cout << " SUPPLY CHAIN PROVENANCE TIMELINE\n";
    std::cout << " Box Serial : " << timeline.front().boxSerialCode
              << " | Medicine: " << timeline.front().medicineName
              << " | Batch: " << timeline.front().batchNumber << "\n";
    std::cout << "====================================================================\n";

    for (const TimelineEntry& entry : timeline) {
        std::cout << " [Block #" << entry.blockId << "] Stage: " << entry.stageName << "\n"
                  << "   Organization : " << entry.organizationName
                  << " (" << entry.locationCity << ")\n"
                  << "   Details      : " << entry.actionDetails << "\n"
                  << "   Timestamp    : " << entry.timestamp << "\n"
                  << "   Prev Hash    : " << entry.previousHash.substr(0, 16) << "...\n"
                  << "   Curr Hash    : " << entry.currentHash.substr(0, 16) << "...\n"
                  << " ------------------------------------------------------------------\n";
    }
}

void CLIController::run() {
    while (true) {
        std::cout << "\n============================================================\n";
        std::cout << "  PHARMACEUTICAL SUPPLY CHAIN CRYPTOGRAPHIC LEDGER (CLI)\n";
        std::cout << "============================================================\n";
        std::cout << "  1. Stakeholder Login (Manufacturer / Warehouse / Transporter / Pharmacy)\n";
        std::cout << "  2. Public Blockchain Explorer (Verify Strip / Track Box / Analytics)\n";
        std::cout << "  0. Exit Application\n";
        std::cout << "------------------------------------------------------------\n";

        int choice = readIntPrompt("Select option: ");
        if (choice == 0) {
            std::cout << "Exiting application. Goodbye!\n";
            break;
        } else if (choice == 1) {
            handleLogin();
        } else if (choice == 2) {
            runPublicExplorerMenu();
        } else {
            std::cout << "  [!] Invalid option.\n";
        }
    }
}

void CLIController::handleLogin() {
    std::cout << "\n--- STAKEHOLDER AUTHENTICATION ---\n";
    std::cout << "Select Portal Role:\n"
              << "  1. MANUFACTURER\n"
              << "  2. TRANSPORTER\n"
              << "  3. WAREHOUSE\n"
              << "  4. PHARMACY\n";

    int roleChoice = readIntPrompt("Role (1-4): ");
    std::string selectedRole;

    if (roleChoice == 1) {
        selectedRole = "MANUFACTURER";
    } else if (roleChoice == 2) {
        selectedRole = "TRANSPORTER";
    } else if (roleChoice == 3) {
        selectedRole = "WAREHOUSE";
    } else if (roleChoice == 4) {
        selectedRole = "PHARMACY";
    } else {
        std::cout << "  [!] Invalid role selection.\n";
        return;
    }

    std::string username = readLinePrompt("Username: ");
    std::string password = readLinePrompt("Password: ");

    try {
        std::unique_ptr<User> user = db.authenticateUser(username, selectedRole, password);
        if (!user) {
            std::cout << "  [ACCESS DENIED] Invalid credentials for role " << selectedRole << ".\n";
            return;
        }

        user->displayDashboard();
        const std::string role = user->getRole();

        if (role == "MANUFACTURER") {
            runManufacturerMenu(*user);
        } else if (role == "TRANSPORTER") {
            runTransporterMenu(*user);
        } else if (role == "WAREHOUSE") {
            runWarehouseMenu(*user);
        } else if (role == "PHARMACY") {
            runPharmacyMenu(*user);
        }
    } catch (const std::exception& ex) {
        std::cout << "  [ERROR] " << ex.what() << "\n";
    }
}

void CLIController::runManufacturerMenu(const User& user) {
    while (true) {
        std::cout << "\n--- MANUFACTURER ACTIONS (" << user.getUsername() << ") ---\n";
        std::cout << "  1. View Registered Medicine Products\n";
        std::cout << "  2. Register New Medicine Product Formula\n";
        std::cout << "  3. Manufacture New Box & Generate Genesis Block + Strip Serials\n";
        std::cout << "  0. Logout\n";

        int choice = readIntPrompt("Choice: ");
        if (choice == 0) {
            break;
        }

        try {
            int mfgId = db.getManufacturerIdForUser(user.getUserId());

            if (choice == 1) {
                std::vector<Product> products = db.getProductsByManufacturer(mfgId);
                std::cout << "\nRegistered Products:\n";
                for (const Product& p : products) {
                    std::cout << "  ";
                    p.displayInfo();
                }
            } else if (choice == 2) {
                std::string medName = readLinePrompt("Medicine Name: ");
                int dosageMg = readIntPrompt("Dosage (mg): ");
                int shelfLife = readIntPrompt("Shelf Life (months): ");
                int newProdId = db.createProduct(mfgId, medName, dosageMg, shelfLife);
                std::cout << "  [SUCCESS] Product created with Product ID: " << newProdId << "\n";
            } else if (choice == 3) {
                std::vector<Product> products = db.getProductsByManufacturer(mfgId);
                std::cout << "\nAvailable Products:\n";
                for (const Product& p : products) {
                    std::cout << "  ";
                    p.displayInfo();
                }

                int productId = readIntPrompt("Enter Product ID: ");
                std::string batchNum = readLinePrompt("Batch Number (e.g., BN-2026-15): ");
                std::string boxSerial = readLinePrompt("Box Serial Code (e.g., BOX-2026-0121): ");
                int stripCount = readIntPrompt("Total Strips in Box (e.g., 5, 10, 20): ");
                std::string mfgDate = readLinePrompt("Manufactured Date (YYYY-MM-DD): ");
                std::string expDate = readLinePrompt("Expiry Date (YYYY-MM-DD): ");
                std::string details = readLinePrompt("Action Details (e.g., Sealed at Karachi Plant): ");

                std::vector<std::string> strips;
                std::string genesisHash;
                int boxId = db.createBoxWithGenesisBlock(
                    productId, user.getUserId(), batchNum, boxSerial,
                    stripCount, mfgDate, expDate, details, strips, genesisHash
                );

                sessionLedger.addBlock(boxId, user.getUserId(), "MANUFACTURED", details, mfgDate);

                std::string lotNumber = readLinePrompt("Raw Material Lot Number (blank to skip): ");
                if (!lotNumber.empty()) {
                    if (db.linkBoxToLot(boxSerial, lotNumber)) {
                        std::cout << "  Box linked to lot " << lotNumber << "\n";
                    } else {
                        std::cout << "  [WARNING] Lot not found, box not linked.\n";
                    }
                }

                std::cout << "\n  [SUCCESS] Box #" << boxId << " (" << boxSerial << ") registered!\n";
                std::cout << "  Genesis SHA-256 Hash : " << genesisHash << "\n";
                std::cout << "  Generated " << strips.size() << " Child Strip Serials:\n";
                for (const std::string& s : strips) {
                    std::cout << "    -> " << s << "\n";
                }
            }
        } catch (const std::exception& ex) {
            std::cout << "  [DATABASE / VALIDATION ERROR] " << ex.what() << "\n";
        }
    }
}

void CLIController::runTransporterMenu(const User& user) {
    while (true) {
        std::cout << "\n--- TRANSPORTER ACTIONS (" << user.getUsername() << ") ---\n";
        std::cout << "  1. Log Cold-Chain Transit Checkpoint (IN_TRANSIT)\n";
        std::cout << "  0. Logout\n";

        int choice = readIntPrompt("Choice: ");
        if (choice == 0) {
            break;
        }
        if (choice == 1) {
            try {
                std::string boxSerial = readLinePrompt("Enter Box Serial Code: ");
                std::string status;
                int boxId = db.getBoxIdBySerial(boxSerial, status);
                std::cout << "  Current Box Status: " << status << "\n";

                std::string details = readLinePrompt("Transit Checkpoint Details: ");
                std::string newHash;
                int blockId = db.appendSupplyChainBlock(
                    boxId, user.getUserId(), "IN_TRANSIT", details, newHash
                );
                sessionLedger.addBlock(boxId, user.getUserId(), "IN_TRANSIT", details, "NOW");

                std::cout << "  [SUCCESS] Block #" << blockId << " chained (IN_TRANSIT).\n";
                std::cout << "  New SHA-256 Hash: " << newHash << "\n";
            } catch (const std::exception& ex) {
                std::cout << "  [ERROR] " << ex.what() << "\n";
            }
        }
    }
}

void CLIController::runWarehouseMenu(const User& user) {
    while (true) {
        std::cout << "\n--- WAREHOUSE ACTIONS (" << user.getUsername() << ") ---\n";
        std::cout << "  1. View Assigned Storage Zones\n";
        std::cout << "  2. Log Warehouse Storage Arrival (WAREHOUSE_STORED)\n";
        std::cout << "  0. Logout\n";

        int choice = readIntPrompt("Choice: ");
        if (choice == 0) {
            break;
        }

        try {
            if (choice == 1) {
                std::vector<std::string> zones = db.getWarehouseZonesForUser(user.getUserId());
                std::cout << "\nAssigned Warehouse Zones:\n";
                for (const std::string& z : zones) {
                    std::cout << "  - " << z << "\n";
                }
            } else if (choice == 2) {
                std::string boxSerial = readLinePrompt("Enter Box Serial Code: ");
                std::string status;
                int boxId = db.getBoxIdBySerial(boxSerial, status);
                std::cout << "  Current Box Status: " << status << "\n";

                std::string zoneCode = readLinePrompt("Target Zone Code (e.g., LHR-C1): ");
                std::string notes = readLinePrompt("Storage Notes: ");
                std::string fullDetails = "Stored in Zone " + zoneCode + " - " + notes;

                std::string newHash;
                int blockId = db.appendSupplyChainBlock(
                    boxId, user.getUserId(), "WAREHOUSE_STORED", fullDetails, newHash
                );
                sessionLedger.addBlock(boxId, user.getUserId(), "WAREHOUSE_STORED", fullDetails, "NOW");

                std::cout << "  [SUCCESS] Block #" << blockId << " chained (WAREHOUSE_STORED).\n";
                std::cout << "  New SHA-256 Hash: " << newHash << "\n";
            }
        } catch (const std::exception& ex) {
            std::cout << "  [ERROR] " << ex.what() << "\n";
        }
    }
}

void CLIController::runPharmacyMenu(const User& user) {
    while (true) {
        std::cout << "\n--- PHARMACY ACTIONS (" << user.getUsername() << ") ---\n";
        std::cout << "  1. Receive Box into Pharmacy Inventory (AT_PHARMACY)\n";
        std::cout << "  2. Record Patient Sale / Dispense Box (SOLD)\n";
        std::cout << "  0. Logout\n";

        int choice = readIntPrompt("Choice: ");
        if (choice == 0) {
            break;
        }

        if (choice == 1 || choice == 2) {
            try {
                std::string boxSerial = readLinePrompt("Enter Box Serial Code: ");
                std::string status;
                int boxId = db.getBoxIdBySerial(boxSerial, status);
                std::cout << "  Current Box Status: " << status << "\n";

                std::string stage = (choice == 1) ? "AT_PHARMACY" : "SOLD";
                std::string details = readLinePrompt("Action Details: ");

                std::string newHash;
                int blockId = db.appendSupplyChainBlock(
                    boxId, user.getUserId(), stage, details, newHash
                );
                sessionLedger.addBlock(boxId, user.getUserId(), stage, details, "NOW");

                std::cout << "  [SUCCESS] Block #" << blockId << " chained (" << stage << ").\n";
                std::cout << "  New SHA-256 Hash: " << newHash << "\n";
            } catch (const std::exception& ex) {
                std::cout << "  [ERROR] " << ex.what() << "\n";
            }
        }
    }
}

void CLIController::runPublicExplorerMenu() {
    while (true) {
        std::cout << "\n============================================================\n";
        std::cout << "  PUBLIC BLOCKCHAIN EXPLORER (NO LOGIN REQUIRED)\n";
        std::cout << "============================================================\n";
        std::cout << "  1. Verify Customer Strip Serial Code (One-Time Anti-Cloning Check)\n";
        std::cout << "  2. Track Full Supply Chain by Box Serial Code\n";
        std::cout << "  3. Track Full Supply Chain by Block SHA-256 Hash\n";
        std::cout << "  4. Cryptographic Chain & Tail-Block Tamper Audit\n";
        std::cout << "  5. City-Wise Medicine Demand & Sales Analytics\n";
        std::cout << "  0. Back to Main Menu\n";

        int choice = readIntPrompt("Select option: ");
        if (choice == 0) {
            break;
        }

        try {
            if (choice == 1) {
                std::string stripCode = readLinePrompt("Enter Strip Serial Code (e.g., BOX-2026-0070-S01): ");
                StripVerificationResult res = db.verifyStripAndGetBox(stripCode);

                std::cout << "\n  [GENUINE MEDICINE VERIFIED]\n"
                          << "  Medicine Name : " << res.medicineName << "\n"
                          << "  Batch Number  : " << res.batchNumber << "\n"
                          << "  Parent Box    : " << res.boxSerialCode << "\n"
                          << "  Box Status    : " << res.currentStatus << "\n"
                          << "  Verified At   : " << res.verifiedTimestamp << "\n";

                std::vector<TimelineEntry> timeline = db.getTimelineByBoxSerial(res.boxSerialCode);
                printTimeline(timeline);
            } else if (choice == 2) {
                std::string boxSerial = readLinePrompt("Enter Box Serial Code (e.g., BOX-2026-0001): ");
                std::vector<TimelineEntry> timeline = db.getTimelineByBoxSerial(boxSerial);
                printTimeline(timeline);
            } else if (choice == 3) {
                std::string hash = readLinePrompt("Enter 64-char Block SHA-256 Hash: ");
                std::vector<TimelineEntry> timeline = db.getTimelineByBlockHash(hash);
                printTimeline(timeline);
            } else if (choice == 4) {
                std::string boxSerial = readLinePrompt("Enter Box Serial Code to Audit: ");
                std::vector<AuditEntry> auditRows;
                std::string anchorStatus;
                bool ok = db.auditBoxIntegrity(boxSerial, auditRows, anchorStatus);

                std::cout << "\n--- CRYPTOGRAPHIC INTEGRITY AUDIT REPORT ---\n";
                for (const AuditEntry& row : auditRows) {
                    std::cout << "  Block #" << row.blockId
                              << " [" << row.stageName << "] -> "
                              << row.integrityStatus << "\n";
                }
                std::cout << "  External Witness -> " << anchorStatus << "\n";
                std::cout << "  OVERALL VERDICT  -> "
                          << (ok ? "PASS: Chain 100% Authentic" : "FAIL: TAMPERING DETECTED!")
                          << "\n";
            } else if (choice == 5) {
                std::vector<CitySalesStat> stats = db.getCityMedicineSalesAnalytics();
                std::cout << "\n--- CITY-WISE MEDICINE DEMAND ANALYTICS ---\n";
                std::cout << std::left
                          << std::setw(15) << "City"
                          << std::setw(26) << "Medicine"
                          << std::setw(12) << "Boxes"
                          << std::setw(16) << "Verified Strips"
                          << "Rank\n";
                std::cout << "--------------------------------------------------------------------------\n";
                for (const CitySalesStat& s : stats) {
                    std::cout << std::left
                              << std::setw(15) << s.city
                              << std::setw(26) << s.medicineName
                              << std::setw(12) << s.boxesSold
                              << std::setw(16) << s.verifiedStrips
                              << "#" << s.cityRank << "\n";
                }
            }
        } catch (const std::exception& ex) {

            std::string msg = ex.what();

            if (msg.rfind("Alert!", 0) == 0) {

                std::cout << "\n" << msg << "\n";

            } else {

                std::cout << "\n  [ALERT / ERROR] " << msg << "\n";

            }

        }
    }
}