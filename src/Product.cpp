#include "Product.h"
#include <iostream>
#include <stdexcept>

Product::Product(int productId, int manufacturerId, const std::string& medicineName,
                 int dosageMg, int shelfLifeMonths)
    : productId(productId), manufacturerId(manufacturerId), medicineName(medicineName),
      dosageMg(dosageMg), shelfLifeMonths(shelfLifeMonths) {
    if (dosageMg <= 0 || shelfLifeMonths <= 0) {
        throw std::invalid_argument("Dosage and shelf life must be greater than zero.");
    }
}

int Product::getProductId() const { return productId; }
int Product::getManufacturerId() const { return manufacturerId; }
std::string Product::getMedicineName() const { return medicineName; }
int Product::getDosageMg() const { return dosageMg; }
int Product::getShelfLifeMonths() const { return shelfLifeMonths; }

void Product::displayInfo() const {
    std::cout << "Product #" << productId << ": " << medicineName
              << " (" << dosageMg << " mg, Shelf Life: " << shelfLifeMonths << " months)\n";
}