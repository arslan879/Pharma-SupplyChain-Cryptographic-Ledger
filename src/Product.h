#ifndef PRODUCT_H
#define PRODUCT_H

#include <string>

class Product {
private:
    int productId;
    int manufacturerId;
    std::string medicineName;
    int dosageMg;
    int shelfLifeMonths;

public:
    Product(int productId, int manufacturerId, const std::string& medicineName,
            int dosageMg, int shelfLifeMonths);

    int getProductId() const;
    int getManufacturerId() const;
    std::string getMedicineName() const;
    int getDosageMg() const;
    int getShelfLifeMonths() const;

    void displayInfo() const;
};

#endif