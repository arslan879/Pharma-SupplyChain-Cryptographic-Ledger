-- ============================================================================
-- FILE 1: 01_schema.sql
-- Project: Hybrid Relational-Ledger Cryptographic Provenance System
-- Purpose: Creates all 14 normalized tables (3NF/BCNF) with referential
--          integrity actions and locks Ledger_Blocks against UPDATE/DELETE
-- ============================================================================

CREATE EXTENSION IF NOT EXISTS pgcrypto;

-- 1. System Users (Authentication & Role-Based Access Control)
CREATE TABLE System_Users (
    user_id SERIAL PRIMARY KEY,
    username VARCHAR(50) UNIQUE NOT NULL,
    password_hash VARCHAR(64) NOT NULL CHECK (LENGTH(password_hash) = 64),
    role VARCHAR(30) NOT NULL CHECK (role IN ('MANUFACTURER', 'WAREHOUSE', 'TRANSPORTER', 'PHARMACY')),
    created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
);

-- 2. Suppliers
CREATE TABLE Suppliers (
    supplier_id SERIAL PRIMARY KEY,
    supplier_name VARCHAR(100) NOT NULL,
    country VARCHAR(60) NOT NULL,
    license_number VARCHAR(50) UNIQUE NOT NULL
);

-- 3. Raw Materials (Active Pharmaceutical Ingredients & Excipients)
CREATE TABLE Raw_Materials (
    material_id SERIAL PRIMARY KEY,
    material_name VARCHAR(100) UNIQUE NOT NULL,
    storage_temp_celsius NUMERIC(5,2) NOT NULL CHECK (storage_temp_celsius BETWEEN -80.00 AND 50.00)
);

-- 4. Supplier_Materials (M:N Bridge Table #1)
CREATE TABLE Supplier_Materials (
    supplier_id INT NOT NULL REFERENCES Suppliers(supplier_id) ON DELETE RESTRICT ON UPDATE CASCADE,
    material_id INT NOT NULL REFERENCES Raw_Materials(material_id) ON DELETE RESTRICT ON UPDATE CASCADE,
    unit_cost NUMERIC(10,2) NOT NULL CHECK (unit_cost >= 0),
    PRIMARY KEY (supplier_id, material_id)
);

-- 5. Manufacturers (1:1 with System_Users)
CREATE TABLE Manufacturers (
    manufacturer_id SERIAL PRIMARY KEY,
    user_id INT UNIQUE NOT NULL REFERENCES System_Users(user_id) ON DELETE RESTRICT ON UPDATE CASCADE,
    factory_name VARCHAR(100) NOT NULL,
    city VARCHAR(60) NOT NULL,
    gmp_certified BOOLEAN NOT NULL DEFAULT TRUE
);

-- 6. Products (Medicine Formulas / Master Definitions)
CREATE TABLE Products (
    product_id SERIAL PRIMARY KEY,
    manufacturer_id INT NOT NULL REFERENCES Manufacturers(manufacturer_id) ON DELETE RESTRICT ON UPDATE CASCADE,
    medicine_name VARCHAR(100) NOT NULL,
    dosage_mg INT NOT NULL CHECK (dosage_mg > 0),
    shelf_life_months INT NOT NULL CHECK (shelf_life_months > 0)
);

-- 7. Product_Formulation (M:N Bridge Table #2: Medicine <-> Raw Materials)
CREATE TABLE Product_Formulation (
    product_id INT NOT NULL REFERENCES Products(product_id) ON DELETE CASCADE ON UPDATE CASCADE,
    material_id INT NOT NULL REFERENCES Raw_Materials(material_id) ON DELETE RESTRICT ON UPDATE CASCADE,
    quantity_mg NUMERIC(8,2) NOT NULL CHECK (quantity_mg > 0),
    PRIMARY KEY (product_id, material_id)
);

-- 8. Warehouses (1:1 with System_Users + Self-Referencing Hierarchy)
CREATE TABLE Warehouses (
    warehouse_id SERIAL PRIMARY KEY,
    user_id INT UNIQUE NOT NULL REFERENCES System_Users(user_id) ON DELETE RESTRICT ON UPDATE CASCADE,
    parent_warehouse_id INT NULL REFERENCES Warehouses(warehouse_id) ON DELETE SET NULL ON UPDATE CASCADE,
    warehouse_name VARCHAR(100) NOT NULL,
    city VARCHAR(60) NOT NULL
);

-- 9. Warehouse_Zones (1:N Weak / Dependent Entity on Warehouses)
CREATE TABLE Warehouse_Zones (
    warehouse_id INT NOT NULL REFERENCES Warehouses(warehouse_id) ON DELETE CASCADE ON UPDATE CASCADE,
    zone_code VARCHAR(20) NOT NULL,
    zone_type VARCHAR(40) NOT NULL CHECK (zone_type IN ('COLD_STORAGE', 'AMBIENT', 'QUARANTINE')),
    capacity_boxes INT NOT NULL CHECK (capacity_boxes > 0),
    PRIMARY KEY (warehouse_id, zone_code)
);

-- 10. Pharmacies (1:1 with System_Users)
CREATE TABLE Pharmacies (
    pharmacy_id SERIAL PRIMARY KEY,
    user_id INT UNIQUE NOT NULL REFERENCES System_Users(user_id) ON DELETE RESTRICT ON UPDATE CASCADE,
    pharmacy_name VARCHAR(100) NOT NULL,
    city VARCHAR(60) NOT NULL,
    license_id VARCHAR(50) UNIQUE NOT NULL
);

-- 11. Customers (Private End-Buyer / Patient Registry)
CREATE TABLE Customers (
    customer_id SERIAL PRIMARY KEY,
    full_name VARCHAR(100) NOT NULL,
    phone_number VARCHAR(20) NOT NULL,
    city VARCHAR(60) NOT NULL
);

-- 12. Medicine_Boxes (Parent Supply Chain Tracking Unit)
CREATE TABLE Medicine_Boxes (
    box_id SERIAL PRIMARY KEY,
    product_id INT NOT NULL REFERENCES Products(product_id) ON DELETE RESTRICT ON UPDATE CASCADE,
    batch_number VARCHAR(50) NOT NULL,
    box_serial_code VARCHAR(100) UNIQUE NOT NULL,
    strip_count INT NOT NULL CHECK (strip_count > 0),
    manufactured_date DATE NOT NULL,
    expiry_date DATE NOT NULL CHECK (expiry_date > manufactured_date),
    current_status VARCHAR(30) NOT NULL DEFAULT 'MANUFACTURED'
        CHECK (current_status IN ('MANUFACTURED', 'IN_TRANSIT', 'WAREHOUSE_STORED', 'AT_PHARMACY', 'SOLD'))
);

-- 13. Strip_Serials (Child One-Time Anti-Cloning Verification Table)
CREATE TABLE Strip_Serials (
    strip_id SERIAL PRIMARY KEY,
    box_id INT NOT NULL REFERENCES Medicine_Boxes(box_id) ON DELETE CASCADE ON UPDATE CASCADE,
    strip_serial_code VARCHAR(120) UNIQUE NOT NULL,
    is_scanned BOOLEAN NOT NULL DEFAULT FALSE,
    scanned_at TIMESTAMP NULL,
    customer_id INT NULL REFERENCES Customers(customer_id) ON DELETE SET NULL ON UPDATE CASCADE
);

-- 14. Ledger_Blocks (Append-Only Cryptographic Audit Trail)
CREATE TABLE Ledger_Blocks (
    block_id SERIAL PRIMARY KEY,
    box_id INT NOT NULL REFERENCES Medicine_Boxes(box_id) ON DELETE RESTRICT ON UPDATE RESTRICT,
    actor_user_id INT NOT NULL REFERENCES System_Users(user_id) ON DELETE RESTRICT ON UPDATE CASCADE,
    stage_name VARCHAR(40) NOT NULL
        CHECK (stage_name IN ('MANUFACTURED', 'IN_TRANSIT', 'WAREHOUSE_STORED', 'AT_PHARMACY', 'SOLD')),
    action_details TEXT NOT NULL,
    block_timestamp TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    previous_hash VARCHAR(64) NOT NULL CHECK (LENGTH(previous_hash) = 64),
    current_hash VARCHAR(64) UNIQUE NOT NULL CHECK (LENGTH(current_hash) = 64)
);

-- Statement-Level Immutability Trigger (Blocks UPDATE/DELETE even on 0 rows)
CREATE OR REPLACE FUNCTION enforce_ledger_immutability()
RETURNS TRIGGER AS $$
BEGIN
    RAISE EXCEPTION 'SECURITY VIOLATION: Ledger_Blocks is immutable. % operations are forbidden.', TG_OP;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER trg_prevent_ledger_tampering
BEFORE UPDATE OR DELETE ON Ledger_Blocks
FOR EACH STATEMENT
EXECUTE FUNCTION enforce_ledger_immutability();