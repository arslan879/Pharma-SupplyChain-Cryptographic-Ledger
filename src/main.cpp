#include "CLIController.h"
#include "DatabaseManager.h"
#include "LedgerChain.h"
#include <iostream>
#include <stdexcept>
#include <string>

int main() {
    // Update password to match your local PostgreSQL installation
    const std::string connInfo =
        "host=localhost port=5432 dbname=pharma_ledger_v2 user=postgres password=12121212";

    try {
        std::cout << "Connecting to PostgreSQL database (pharma_ledger_v2)...\n";
        DatabaseManager dbManager(connInfo, "checkpoint_anchors.dat");
        std::cout << "Connected successfully!\n";

        LedgerChain sessionLedger;
        CLIController cli(dbManager, sessionLedger);
        cli.run();
    } catch (const std::exception& ex) {
        std::cerr << "[FATAL STARTUP ERROR] " << ex.what() << "\n";
        return 1;
    }

    return 0;
}