#ifndef USER_H
#define USER_H

#include <string>

class User {
protected:
    int userId;
    std::string username;
    std::string role;

public:
    User(int userId, const std::string& username, const std::string& role);
    virtual ~User() = default;

    int getUserId() const;
    std::string getUsername() const;
    std::string getRole() const;

    virtual std::string getAllowedStage() const = 0;
    virtual void displayDashboard() const = 0;
};

class ManufacturerUser : public User {
private:
    std::string factoryName;
    std::string city;

public:
    ManufacturerUser(int userId, const std::string& username,
                     const std::string& factoryName, const std::string& city);

    std::string getFactoryName() const;
    std::string getCity() const;
    std::string getAllowedStage() const override;
    void displayDashboard() const override;
};

class TransporterUser : public User {
private:
    std::string fleetCompany;

public:
    TransporterUser(int userId, const std::string& username,
                    const std::string& fleetCompany);

    std::string getAllowedStage() const override;
    void displayDashboard() const override;
};

class WarehouseUser : public User {
private:
    std::string warehouseName;
    std::string city;

public:
    WarehouseUser(int userId, const std::string& username,
                  const std::string& warehouseName, const std::string& city);

    std::string getWarehouseName() const;
    std::string getCity() const;
    std::string getAllowedStage() const override;
    void displayDashboard() const override;
};

class PharmacyUser : public User {
private:
    std::string pharmacyName;
    std::string city;

public:
    PharmacyUser(int userId, const std::string& username,
                 const std::string& pharmacyName, const std::string& city);

    std::string getPharmacyName() const;
    std::string getCity() const;
    std::string getAllowedStage() const override;
    void displayDashboard() const override;
};

#endif