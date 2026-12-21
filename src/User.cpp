#include "User.h"
#include <iostream>

User::User(int userId, const std::string& username, const std::string& role)
    : userId(userId), username(username), role(role) {}

int User::getUserId() const { return userId; }
std::string User::getUsername() const { return username; }
std::string User::getRole() const { return role; }

// --- ManufacturerUser ---
ManufacturerUser::ManufacturerUser(int userId, const std::string& username,
                                   const std::string& factoryName, const std::string& city)
    : User(userId, username, "MANUFACTURER"), factoryName(factoryName), city(city) {}

std::string ManufacturerUser::getFactoryName() const { return factoryName; }
std::string ManufacturerUser::getCity() const { return city; }
std::string ManufacturerUser::getAllowedStage() const { return "MANUFACTURED"; }

void ManufacturerUser::displayDashboard() const {
    std::cout << "\n[MANUFACTURER PORTAL] " << factoryName << " (" << city << ")"
              << " | User: " << username << "\n"
              << "  -> Action Permitted: Create Medicine Box & Genesis Block (MANUFACTURED)\n";
}

// --- TransporterUser ---
TransporterUser::TransporterUser(int userId, const std::string& username,
                                 const std::string& fleetCompany)
    : User(userId, username, "TRANSPORTER"), fleetCompany(fleetCompany) {}

std::string TransporterUser::getAllowedStage() const { return "IN_TRANSIT"; }

void TransporterUser::displayDashboard() const {
    std::cout << "\n[TRANSPORTER PORTAL] Fleet: " << fleetCompany
              << " | User: " << username << "\n"
              << "  -> Action Permitted: Log Cold-Chain Transit Checkpoint (IN_TRANSIT)\n";
}

// --- WarehouseUser ---
WarehouseUser::WarehouseUser(int userId, const std::string& username,
                             const std::string& warehouseName, const std::string& city)
    : User(userId, username, "WAREHOUSE"), warehouseName(warehouseName), city(city) {}

std::string WarehouseUser::getWarehouseName() const { return warehouseName; }
std::string WarehouseUser::getCity() const { return city; }
std::string WarehouseUser::getAllowedStage() const { return "WAREHOUSE_STORED"; }

void WarehouseUser::displayDashboard() const {
    std::cout << "\n[WAREHOUSE PORTAL] " << warehouseName << " (" << city << ")"
              << " | User: " << username << "\n"
              << "  -> Action Permitted: Assign Storage Zone (WAREHOUSE_STORED)\n";
}

// --- PharmacyUser ---
PharmacyUser::PharmacyUser(int userId, const std::string& username,
                           const std::string& pharmacyName, const std::string& city)
    : User(userId, username, "PHARMACY"), pharmacyName(pharmacyName), city(city) {}

std::string PharmacyUser::getPharmacyName() const { return pharmacyName; }
std::string PharmacyUser::getCity() const { return city; }
std::string PharmacyUser::getAllowedStage() const { return "AT_PHARMACY"; }

void PharmacyUser::displayDashboard() const {
    std::cout << "\n[PHARMACY PORTAL] " << pharmacyName << " (" << city << ")"
              << " | User: " << username << "\n"
              << "  -> Actions Permitted: Receive Stock (AT_PHARMACY) & Dispense to Patient (SOLD)\n";
}