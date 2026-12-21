#ifndef MEDICINE_BOX_H
#define MEDICINE_BOX_H

#include <string>
#include <vector>

class MedicineBox {
private:
    int boxId;
    int productId;
    std::string batchNumber;
    std::string boxSerialCode;
    int stripCount;
    std::string manufacturedDate;
    std::string expiryDate;
    std::string currentStatus;
    std::vector<std::string> stripSerials;

    void generateStripSerials();

public:
    MedicineBox(int boxId, int productId, const std::string& batchNumber,
                const std::string& boxSerialCode, int stripCount,
                const std::string& manufacturedDate, const std::string& expiryDate);

    int getBoxId() const;
    int getProductId() const;
    std::string getBatchNumber() const;
    std::string getBoxSerialCode() const;
    int getStripCount() const;
    std::string getManufacturedDate() const;
    std::string getExpiryDate() const;
    std::string getCurrentStatus() const;
    const std::vector<std::string>& getStripSerials() const;

    void updateStatus(const std::string& newStatus);
    void displayBoxSummary() const;
};

#endif