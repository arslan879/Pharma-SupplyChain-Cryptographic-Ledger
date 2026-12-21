-- ============================================================================
-- FILE 3: 03_seed.sql
-- Purpose: Populates realistic pharmaceutical master records (30-45 rows per
--          main table), 120 boxes, 600 strips, and 540 SHA-256 chained blocks,
--          then resets table stats for tail-block tamper monitoring
-- ============================================================================

-- 1. System Users (45 Authorized Accounts: 15 Mfg, 10 Warehouse, 5 Transporter, 15 Pharmacy)
INSERT INTO System_Users (username, password_hash, role) VALUES
('mfg_getz', encode(digest('pass123', 'sha256'), 'hex'), 'MANUFACTURER'),
('mfg_searle', encode(digest('pass123', 'sha256'), 'hex'), 'MANUFACTURER'),
('wh_central_lhr', encode(digest('pass123', 'sha256'), 'hex'), 'WAREHOUSE'),
('wh_north_isb', encode(digest('pass123', 'sha256'), 'hex'), 'WAREHOUSE'),
('wh_south_khi', encode(digest('pass123', 'sha256'), 'hex'), 'WAREHOUSE'),
('pharm_clinix_lhr', encode(digest('pass123', 'sha256'), 'hex'), 'PHARMACY'),
('pharm_dwatson_isb', encode(digest('pass123', 'sha256'), 'hex'), 'PHARMACY'),
('pharm_agakhan_khi', encode(digest('pass123', 'sha256'), 'hex'), 'PHARMACY');

INSERT INTO System_Users (username, password_hash, role)
SELECT 'mfg_plant_' || g, encode(digest('pass123', 'sha256'), 'hex'), 'MANUFACTURER' FROM generate_series(3, 15) g;

INSERT INTO System_Users (username, password_hash, role)
SELECT 'wh_hub_' || g, encode(digest('pass123', 'sha256'), 'hex'), 'WAREHOUSE' FROM generate_series(4, 10) g;

INSERT INTO System_Users (username, password_hash, role)
SELECT 'trans_fleet_' || g, encode(digest('pass123', 'sha256'), 'hex'), 'TRANSPORTER' FROM generate_series(1, 5) g;

INSERT INTO System_Users (username, password_hash, role)
SELECT 'pharm_branch_' || g, encode(digest('pass123', 'sha256'), 'hex'), 'PHARMACY' FROM generate_series(4, 15) g;

-- 2. Suppliers (30 Global & Local API/Excipient Suppliers)
INSERT INTO Suppliers (supplier_name, country, license_number) VALUES
('ChemCore API Ltd', 'Switzerland', 'LIC-CH-9012'),
('BioSynth Active Ingredients', 'Germany', 'LIC-DE-4410'),
('PakChem Excipients', 'Pakistan', 'LIC-PK-1104'),
('SinoPharm Raw Exports', 'China', 'LIC-CN-7781');

INSERT INTO Suppliers (supplier_name, country, license_number)
SELECT 'GlobalPharma Chem #' || g,
       (ARRAY['Switzerland', 'Germany', 'Pakistan', 'China', 'UK', 'Japan'])[1 + (g % 6)],
       'LIC-SUP-' || LPAD(g::TEXT, 4, '0')
FROM generate_series(5, 30) g;

-- 3. Raw Materials (30 Pharmaceutical Ingredients)
INSERT INTO Raw_Materials (material_name, storage_temp_celsius) VALUES
('Paracetamol BP Grade', 22.00),
('Amoxicillin Trihydrate', 18.00),
('Insulin Glargine Recombinant', 4.00),
('Clavulanate Potassium', 15.00),
('Microcrystalline Cellulose', 25.00);

INSERT INTO Raw_Materials (material_name, storage_temp_celsius)
SELECT 'Active Compound API-' || LPAD(g::TEXT, 2, '0'),
       CASE WHEN g % 4 = 0 THEN 4.00 WHEN g % 4 = 1 THEN 15.00 ELSE 22.00 END
FROM generate_series(6, 30) g;

-- 4. Supplier_Materials (M:N Pricing Records)
INSERT INTO Supplier_Materials (supplier_id, material_id, unit_cost)
SELECT g, g, ROUND((10 + (g * 3.25))::NUMERIC, 2) FROM generate_series(1, 30) g
UNION ALL
SELECT ((g % 30) + 1), (((g + 5) % 30) + 1), ROUND((15 + (g * 2.10))::NUMERIC, 2) FROM generate_series(1, 30) g
ON CONFLICT DO NOTHING;

-- 5. Manufacturers (15 GMP-Certified Factories)
INSERT INTO Manufacturers (user_id, factory_name, city, gmp_certified) VALUES
(1, 'Getz Pharma Plant I', 'Karachi', TRUE),
(2, 'Searle Biosciences Unit', 'Lahore', TRUE);

INSERT INTO Manufacturers (user_id, factory_name, city, gmp_certified)
SELECT (g + 6),
       'PharmaTech Manufacturing Unit #' || g,
       (ARRAY['Lahore', 'Karachi', 'Islamabad', 'Faisalabad', 'Peshawar'])[1 + (g % 5)],
       TRUE
FROM generate_series(3, 15) g;

-- 6. Products (35 Registered Medicine Formulas)
INSERT INTO Products (manufacturer_id, medicine_name, dosage_mg, shelf_life_months) VALUES
(1, 'Panadol Extra', 500, 24),
(1, 'Augmentin Duo', 625, 18),
(2, 'Lantus Cold-Chain Vial', 100, 12),
(2, 'Amoxil Forte', 500, 24);

INSERT INTO Products (manufacturer_id, medicine_name, dosage_mg, shelf_life_months)
SELECT ((g % 15) + 1),
       'MediCare Formula-' || LPAD(g::TEXT, 2, '0'),
       (ARRAY[100, 250, 500, 625, 1000])[1 + (g % 5)],
       (ARRAY[12, 18, 24, 36])[1 + (g % 4)]
FROM generate_series(5, 35) g;

-- 7. Product_Formulation (M:N Ingredient Mappings)
INSERT INTO Product_Formulation (product_id, material_id, quantity_mg) VALUES
(1, 1, 500.00), (1, 5, 120.00),
(2, 2, 500.00), (2, 4, 125.00),
(3, 3, 100.00),
(4, 2, 500.00), (4, 5, 100.00);

INSERT INTO Product_Formulation (product_id, material_id, quantity_mg)
SELECT g, ((g % 30) + 1), 250.00 FROM generate_series(5, 35) g
UNION ALL
SELECT g, (((g + 7) % 30) + 1), 50.00 FROM generate_series(5, 35) g
ON CONFLICT DO NOTHING;

-- 8. Warehouses (10 Hierarchical Hubs) & Warehouse_Zones (30 Dependent Zones)
INSERT INTO Warehouses (user_id, parent_warehouse_id, warehouse_name, city) VALUES
(3, NULL, 'Central National Pharma Hub', 'Lahore'),
(4, 1, 'Northern Regional Cold Hub', 'Islamabad'),
(5, 1, 'Southern Port Distribution Hub', 'Karachi');

INSERT INTO Warehouses (user_id, parent_warehouse_id, warehouse_name, city)
SELECT (g + 18),
       CASE WHEN g <= 6 THEN 1 ELSE 2 END,
       'Regional Depot #' || g,
       (ARRAY['Lahore', 'Islamabad', 'Karachi', 'Multan', 'Rawalpindi'])[1 + (g % 5)]
FROM generate_series(4, 10) g;

INSERT INTO Warehouse_Zones (warehouse_id, zone_code, zone_type, capacity_boxes)
SELECT w, 'Z-COLD-' || w, 'COLD_STORAGE', 4000 FROM generate_series(1, 10) w
UNION ALL
SELECT w, 'Z-AMB-' || w, 'AMBIENT', 12000 FROM generate_series(1, 10) w
UNION ALL
SELECT w, 'Z-QUAR-' || w, 'QUARANTINE', 1000 FROM generate_series(1, 10) w;

-- 9. Pharmacies (15 Retail Dispensaries) & Customers (40 Patients)
INSERT INTO Pharmacies (user_id, pharmacy_name, city, license_id) VALUES
(6, 'Clinix Pharmacy Model Town', 'Lahore', 'PH-LHR-001'),
(7, 'D.Watson Blue Area', 'Islamabad', 'PH-ISB-002'),
(8, 'Aga Khan Dispensary Clifton', 'Karachi', 'PH-KHI-003');

INSERT INTO Pharmacies (user_id, pharmacy_name, city, license_id)
SELECT (g + 30),
       'CityCare Pharmacy Branch #' || g,
       (ARRAY['Lahore', 'Islamabad', 'Karachi', 'Faisalabad', 'Multan'])[1 + (g % 5)],
       'PH-REG-' || LPAD(g::TEXT, 3, '0')
FROM generate_series(4, 15) g;

INSERT INTO Customers (full_name, phone_number, city)
SELECT 'Patient #' || g || ' (' || (ARRAY['Ali', 'Sara', 'Usman', 'Ayesha', 'Bilal', 'Hina', 'Zain', 'Noor'])[1 + (g % 8)] || ')',
       '0300-' || LPAD((1000000 + g * 137)::TEXT, 7, '0'),
       (ARRAY['Lahore', 'Islamabad', 'Karachi', 'Faisalabad', 'Multan'])[1 + (g % 5)]
FROM generate_series(1, 40) g;

-- 10. Bulk Generator: 120 Boxes, 600 Strips, and 540 SHA-256 Chained Blocks
DO $$
DECLARE
    i INT;
    s INT;
    v_box_id INT;
    v_prod_id INT;
    v_mfg_user INT;
    v_wh_user INT;
    v_pharm_user INT;
    v_box_code VARCHAR(100);
    v_prev_hash VARCHAR(64);
    v_curr_hash VARCHAR(64);
    v_details TEXT;
BEGIN
    FOR i IN 1..120 LOOP
        v_prod_id := ((i - 1) % 4) + 1;
        v_mfg_user := CASE WHEN v_prod_id IN (1, 2) THEN 1 ELSE 2 END;
        v_wh_user := ((i - 1) % 3) + 3;
        v_pharm_user := ((i - 1) % 3) + 6;
        v_box_code := 'BOX-2026-' || LPAD(i::TEXT, 4, '0');

        INSERT INTO Medicine_Boxes (
            product_id, batch_number, box_serial_code, strip_count, manufactured_date, expiry_date
        ) VALUES (
            v_prod_id,
            'BN-2026-' || LPAD(((i - 1) / 10 + 1)::TEXT, 2, '0'),
            v_box_code,
            5,
            DATE '2026-09-01' + (i % 30),
            DATE '2028-09-01' + (i % 30)
        ) RETURNING box_id INTO v_box_id;

        -- Generate 5 strips per box (600 strips total)
        FOR s IN 1..5 LOOP
            INSERT INTO Strip_Serials (box_id, strip_serial_code, is_scanned, customer_id)
            VALUES (
                v_box_id,
                v_box_code || '-S0' || s,
                (i <= 60 AND s <= 2),
                CASE WHEN (i <= 60 AND s <= 2) THEN ((i % 40) + 1) ELSE NULL END
            );
        END LOOP;

        -- Block 1: MANUFACTURED (Genesis Block)
        v_prev_hash := REPEAT('0', 64);
        v_details := 'Batch sealed at factory';
        v_curr_hash := encode(digest(v_box_id::TEXT || 'MANUFACTURED' || v_details || v_prev_hash, 'sha256'), 'hex');
        INSERT INTO Ledger_Blocks (box_id, actor_user_id, stage_name, action_details, block_timestamp, previous_hash, current_hash)
        VALUES (v_box_id, v_mfg_user, 'MANUFACTURED', v_details, TIMESTAMP '2026-10-01 08:00:00' + (i || ' hours')::INTERVAL, v_prev_hash, v_curr_hash);

        -- Block 2: IN_TRANSIT
        v_prev_hash := v_curr_hash;
        v_details := 'Dispatched via cold-chain fleet';
        v_curr_hash := encode(digest(v_box_id::TEXT || 'IN_TRANSIT' || v_details || v_prev_hash, 'sha256'), 'hex');
        INSERT INTO Ledger_Blocks (box_id, actor_user_id, stage_name, action_details, block_timestamp, previous_hash, current_hash)
        VALUES (v_box_id, v_mfg_user, 'IN_TRANSIT', v_details, TIMESTAMP '2026-10-02 10:00:00' + (i || ' hours')::INTERVAL, v_prev_hash, v_curr_hash);

        -- Block 3: WAREHOUSE_STORED
        v_prev_hash := v_curr_hash;
        v_details := 'Checked into regional storage zone';
        v_curr_hash := encode(digest(v_box_id::TEXT || 'WAREHOUSE_STORED' || v_details || v_prev_hash, 'sha256'), 'hex');
        INSERT INTO Ledger_Blocks (box_id, actor_user_id, stage_name, action_details, block_timestamp, previous_hash, current_hash)
        VALUES (v_box_id, v_wh_user, 'WAREHOUSE_STORED', v_details, TIMESTAMP '2026-10-03 14:00:00' + (i || ' hours')::INTERVAL, v_prev_hash, v_curr_hash);

        -- Block 4: AT_PHARMACY
        v_prev_hash := v_curr_hash;
        v_details := 'Received at retail pharmacy counter';
        v_curr_hash := encode(digest(v_box_id::TEXT || 'AT_PHARMACY' || v_details || v_prev_hash, 'sha256'), 'hex');
        INSERT INTO Ledger_Blocks (box_id, actor_user_id, stage_name, action_details, block_timestamp, previous_hash, current_hash)
        VALUES (v_box_id, v_pharm_user, 'AT_PHARMACY', v_details, TIMESTAMP '2026-10-05 09:30:00' + (i || ' hours')::INTERVAL, v_prev_hash, v_curr_hash);

        -- Block 5 (First 60 boxes): SOLD (Total = 120*4 + 60 = 540 blocks)
        IF i <= 60 THEN
            v_prev_hash := v_curr_hash;
            v_details := 'Dispensed to verified patient';
            v_curr_hash := encode(digest(v_box_id::TEXT || 'SOLD' || v_details || v_prev_hash, 'sha256'), 'hex');
            INSERT INTO Ledger_Blocks (box_id, actor_user_id, stage_name, action_details, block_timestamp, previous_hash, current_hash)
            VALUES (v_box_id, v_pharm_user, 'SOLD', v_details, TIMESTAMP '2026-10-06 16:00:00' + (i || ' hours')::INTERVAL, v_prev_hash, v_curr_hash);
        END IF;
    END LOOP;
END $$;

-- Reset statistics counters so append-only spy starts cleanly at 0 updates/deletes
SELECT pg_stat_reset();