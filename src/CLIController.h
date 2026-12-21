#ifndef CLI_CONTROLLER_H
#define CLI_CONTROLLER_H

#include "DatabaseManager.h"
#include "LedgerChain.h"
#include "User.h"
#include <string>
#include <vector>

class CLIController {
private:
    DatabaseManager& db;
    LedgerChain& sessionLedger;

    int readIntPrompt(const std::string& prompt);
    std::string readLinePrompt(const std::string& prompt);
    void printTimeline(const std::vector<TimelineEntry>& timeline) const;

    void handleLogin();
    void runManufacturerMenu(const User& user);
    void runTransporterMenu(const User& user);
    void runWarehouseMenu(const User& user);
    void runPharmacyMenu(const User& user);
    void runPublicExplorerMenu();

public:
    CLIController(DatabaseManager& dbManager, LedgerChain& ledger);
    void run();
};

#endif