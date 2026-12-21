#include "MedicineBox.h"
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

MedicineBox::MedicineBox(int boxId, int productId, const std::string& batchNumber,
                         const std::string& boxSerialCode, int stripCount,
                         const std::string& manufacturedDate, const std::string& expiryDate)
    : boxId(boxId), productId(productId), batchNumber(batchNumber),
      boxSerialCode(boxSerialCode), stripCount(stripCount),
      manufacturedDate(manufacturedDate), expiryDate(expiryDate),
      currentStatus("MANUFACTURED") {
    if (stripCount <= 0) {
        throw std::invalid_argument("stripCount must be greater than 0.");
    }
    if (expiryDate <= manufacturedDate) {
        throw std::invalid_argument("expiryDate must be later than manufacturedDate.");
    }
    generateStripSerials();
}

void MedicineBox::generateStripSerials() {
    stripSerials.clear();
    stripSerials.reserve(stripCount);

    for (int i = 1; i <= stripCount; ++i) {
        std::ostringstream oss;
        oss << boxSerialCode << "-S" << std::setw(2) << std::setfill('0') << i;
        stripSerials.push_back(oss.str());
    }
}

int MedicineBox::getBoxId() const { return boxId; }
int MedicineBox::getProductId() const { return productId; }
std::string MedicineBox::getBatchNumber() const { return batchNumber; }
std::string MedicineBox::getBoxSerialCode() const { return boxSerialCode; }
int MedicineBox::getStripCount() const { return stripCount; }
std::string MedicineBox::getManufacturedDate() const { return manufacturedDate; }
std::string MedicineBox::getExpiryDate() const { return expiryDate; }
std::string MedicineBox::getCurrentStatus() const { return currentStatus; }
const std::vector<std::string>& MedicineBox::getStripSerials() const { return stripSerials; }

void MedicineBox::updateStatus(const std::string& newStatus) {
    if (newStatus != "MANUFACTURED" && newStatus != "IN_TRANSIT" &&
        newStatus != "WAREHOUSE_STORED" && newStatus != "AT_PHARMACY" &&
        newStatus != "SOLD") {
        throw std::invalid_argument("Invalid supply chain stage: " + newStatus);
    }
    currentStatus = newStatus;
}

void MedicineBox::displayBoxSummary() const {
    std::cout << "Box [" << boxSerialCode << "] | Batch: " << batchNumber
              << " | Status: " << currentStatus
              << " | Strips Generated: " << stripSerials.size() << "\n";
}