-- ============================================================================
-- FILE: Group25_Phase7_v2_queries_views_indexes.sql
-- PROJECT: Hybrid Relational-Ledger Cryptographic Provenance System (Group 25)
-- AUTHORS: ZAIN UL ABIDDIN (BCSF25M047), ANAYAT RASOOL (BCSF25M051)
-- ============================================================================

-- ============================================================================
-- PART A: 7 REUSABLE VIEWS
-- ============================================================================

-- View 1: vw_public_strip_verification (Security / Access-Restriction View)
-- Lets patients and inspectors verify a strip serial code without seeing private customer details (full_name, phone_number) or internal user accounts (password_hash, user_id). A public role can be granted SELECT only on this view instead of the base tables.
CREATE OR REPLACE VIEW vw_public_strip_verification AS
SELECT
    ss.strip_serial_code,
    mb.box_serial_code,
    p.medicine_name,
    p.dosage_mg,
    mb.batch_number,
    mb.expiry_date,
    ss.is_scanned,
    CASE
        WHEN ss.is_scanned = TRUE THEN 'ALREADY SCANNED - CHECK FOR CLONE'
        ELSE 'GENUINE / UNSCANNED'
    END AS verification_status
FROM Strip_Serials ss
JOIN Medicine_Boxes mb ON ss.box_id = mb.box_id
JOIN Products p ON mb.product_id = p.product_id;

-- View 2: vw_public_box_timeline (Security + Public Explorer View)
-- Displays a box's complete movement history with real factory, warehouse, and pharmacy names while hiding internal login IDs (actor_user_id) and password hashes.
CREATE OR REPLACE VIEW vw_public_box_timeline AS
SELECT
    mb.box_serial_code,
    p.medicine_name,
    mb.batch_number,
    lb.block_id,
    lb.stage_name,
    lb.action_details,
    COALESCE(m.factory_name, w.warehouse_name, ph.pharmacy_name, su.username) AS organization_name,
    COALESCE(m.city, w.city, ph.city, 'In Transit') AS location_city,
    lb.block_timestamp,
    lb.previous_hash,
    lb.current_hash
FROM Ledger_Blocks lb
JOIN Medicine_Boxes mb ON lb.box_id = mb.box_id
JOIN Products p ON mb.product_id = p.product_id
JOIN System_Users su ON lb.actor_user_id = su.user_id
LEFT JOIN Manufacturers m ON su.user_id = m.user_id
LEFT JOIN Warehouses w ON su.user_id = w.user_id
LEFT JOIN Pharmacies ph ON su.user_id = ph.user_id;

-- View 3: vw_city_medicine_sales (Reporting / Analytics View)
-- Summarizes how many boxes arrived at pharmacies (AT_PHARMACY stage) and how many strips were verified by customers in each city for each medicine.
-- Existing live view uses column name boxes_sold; CREATE OR REPLACE cannot
-- rename a view column to boxes_received, so drop it first.
DROP VIEW IF EXISTS vw_city_medicine_sales;
CREATE OR REPLACE VIEW vw_city_medicine_sales AS
SELECT
    ph.city,
    p.medicine_name,
    COUNT(DISTINCT mb.box_id) AS boxes_received,
    COUNT(ss.strip_id) FILTER (WHERE ss.is_scanned = TRUE) AS customer_verified_strips
FROM Medicine_Boxes mb
JOIN Products p ON mb.product_id = p.product_id
JOIN Ledger_Blocks lb ON mb.box_id = lb.box_id AND lb.stage_name = 'AT_PHARMACY'
JOIN Pharmacies ph ON lb.actor_user_id = ph.user_id
LEFT JOIN Strip_Serials ss ON mb.box_id = ss.box_id
GROUP BY ph.city, p.medicine_name;

SELECT * FROM vw_city_medicine_sales ORDER BY city, medicine_name;

-- View 4: vw_warehouse_hierarchy (Hierarchical Reporting View)
-- Wraps the recursive CTE for Warehouses so staff can view central hubs, regional hubs, and sub-depots with depth level and breadcrumb path in one simple SELECT.
CREATE OR REPLACE VIEW vw_warehouse_hierarchy AS
WITH RECURSIVE hub_tree AS (
    SELECT warehouse_id, warehouse_name, city, parent_warehouse_id, 1 AS level,
           warehouse_name::TEXT AS hierarchy_path
    FROM Warehouses
    WHERE parent_warehouse_id IS NULL
    UNION ALL
    SELECT w.warehouse_id, w.warehouse_name, w.city, w.parent_warehouse_id, ht.level + 1,
           ht.hierarchy_path || ' -> ' || w.warehouse_name
    FROM Warehouses w
    JOIN hub_tree ht ON w.parent_warehouse_id = ht.warehouse_id
)
SELECT * FROM hub_tree;

SELECT level, warehouse_name, city, hierarchy_path
FROM vw_warehouse_hierarchy ORDER BY level, warehouse_id;

-- View 5: vw_product_cost_breakdown (Reporting / Cost View)
-- Links each medicine's formulation recipe to its lowest available raw material supplier cost so procurement teams can compare ingredient expenses.
CREATE OR REPLACE VIEW vw_product_cost_breakdown AS
SELECT
    p.medicine_name,
    rm.material_name,
    pf.quantity_mg,
    MIN(sm.unit_cost) AS lowest_supplier_cost_per_unit
FROM Products p
JOIN Product_Formulation pf ON p.product_id = pf.product_id
JOIN Raw_Materials rm ON pf.material_id = rm.material_id
JOIN Supplier_Materials sm ON rm.material_id = sm.material_id
GROUP BY p.medicine_name, rm.material_name, pf.quantity_mg;

SELECT * FROM vw_product_cost_breakdown ORDER BY medicine_name, material_name;


-- View 6: vw_lot_recall_trace (Reporting / Recall Traceability View)
-- Traces one raw-material lot from supplier and material to every medicine
-- box and strip serial that used that lot (Phase 1 Question 3, lot level).
CREATE OR REPLACE VIEW vw_lot_recall_trace AS
SELECT rml.lot_number, rml.status AS lot_status,
       s.supplier_name, rm.material_name, p.medicine_name,
       mb.box_serial_code, mb.batch_number, mb.current_status,
       ss.strip_serial_code, ss.is_scanned
FROM Raw_Material_Lots rml
JOIN Suppliers s ON s.supplier_id = rml.supplier_id
JOIN Raw_Materials rm ON rm.material_id = rml.material_id
JOIN Box_Material_Lots bml ON bml.lot_id = rml.lot_id
JOIN Medicine_Boxes mb ON mb.box_id = bml.box_id
JOIN Products p ON p.product_id = mb.product_id
JOIN Strip_Serials ss ON ss.box_id = mb.box_id;

SELECT lot_number, medicine_name, box_serial_code, batch_number,
       current_status, strip_serial_code, is_scanned
FROM vw_lot_recall_trace
WHERE lot_number = 'LOT-AMOX-2026-001'
ORDER BY box_serial_code, strip_serial_code;

-- View 7: vw_counterfeit_hotspots (Reporting / Counterfeit Hotspot View)
-- Counts duplicate strip-verification attempts by pharmacy and city from
-- Verification_Attempts (Phase 1 Question 2). Empty until a duplicate scan
-- is logged by the application.
CREATE OR REPLACE VIEW vw_counterfeit_hotspots AS
SELECT ph.pharmacy_name, ph.city,
       COUNT(*) AS duplicate_attempts,
       MAX(va.attempted_at) AS last_attempt_at
FROM Verification_Attempts va
JOIN Pharmacies ph ON ph.pharmacy_id = va.pharmacy_id
WHERE va.result = 'DUPLICATE'
GROUP BY ph.pharmacy_name, ph.city;

SELECT * FROM vw_counterfeit_hotspots ORDER BY duplicate_attempts DESC;

-- ============================================================================
-- PART B: 24 DOMAIN QUERIES
-- ============================================================================

-- --- 3.1 Multi-Table JOINs (6 Queries — Includes Outer Joins & Self-Join) ---

-- Q1. What is the complete supply chain history of box BOX-2026-0001, showing the medicine name, stage, organization name, user role, and timestamp?
-- Category: Multi-table JOIN (INNER JOIN + 3 LEFT JOINs across 7 tables)
SELECT lb.block_id, mb.box_serial_code, p.medicine_name, lb.stage_name,
       COALESCE(m.factory_name, w.warehouse_name, ph.pharmacy_name, su.username) AS organization_name,
       su.role, lb.block_timestamp
FROM Ledger_Blocks lb
JOIN Medicine_Boxes mb ON lb.box_id = mb.box_id
JOIN Products p ON mb.product_id = p.product_id
JOIN System_Users su ON lb.actor_user_id = su.user_id
LEFT JOIN Manufacturers m ON su.user_id = m.user_id
LEFT JOIN Warehouses w ON su.user_id = w.user_id
LEFT JOIN Pharmacies ph ON su.user_id = ph.user_id
WHERE mb.box_serial_code = 'BOX-2026-0001'
ORDER BY lb.block_id;

-- Q2. For all 35 registered medicines, how many physical boxes have been manufactured (including formulas with zero boxes produced)?

SELECT p.product_id, p.medicine_name, m.factory_name,
       COUNT(mb.box_id) AS boxes_manufactured
FROM Products p
JOIN Manufacturers m ON p.manufacturer_id = m.manufacturer_id
LEFT JOIN Medicine_Boxes mb ON p.product_id = mb.product_id
GROUP BY p.product_id, p.medicine_name, m.factory_name
ORDER BY boxes_manufactured DESC, p.product_id ASC;

-- Q3. Which tablet strips has each registered customer scanned (keeping customers who have not scanned any strips yet)?
-- Category: Multi-table LEFT OUTER JOIN (4 tables)
SELECT c.customer_id, c.full_name, c.city,
       ss.strip_serial_code, p.medicine_name
FROM Customers c
LEFT JOIN Strip_Serials ss ON c.customer_id = ss.customer_id
LEFT JOIN Medicine_Boxes mb ON ss.box_id = mb.box_id
LEFT JOIN Products p ON mb.product_id = p.product_id
ORDER BY (ss.strip_serial_code IS NULL), c.customer_id, ss.strip_serial_code;

-- Q4. Which suppliers provide cold-chain raw materials (<= 8.0 C), and which registered medicines use those materials?
-- Category: Multi-table INNER JOIN (5 tables)
SELECT DISTINCT s.supplier_name, s.country, rm.material_name,
       rm.storage_temp_celsius, p.medicine_name
FROM Suppliers s
JOIN Supplier_Materials sm ON s.supplier_id = sm.supplier_id
JOIN Raw_Materials rm ON sm.material_id = rm.material_id
JOIN Product_Formulation pf ON rm.material_id = pf.material_id
JOIN Products p ON pf.product_id = p.product_id
WHERE rm.storage_temp_celsius <= 8.00
ORDER BY p.medicine_name, rm.material_name, s.supplier_name;

-- Q5. For every warehouse, what is its parent central hub (if any) and how many boxes fit in its COLD_STORAGE zone?
-- Category: Self-JOIN + LEFT OUTER JOIN (Warehouses + Warehouse_Zones)
SELECT w.warehouse_name, w.city,
       COALESCE(parent.warehouse_name, 'TOP-LEVEL HUB') AS parent_hub,
       wz.zone_code, wz.capacity_boxes AS cold_capacity_boxes
FROM Warehouses w
LEFT JOIN Warehouses parent ON w.parent_warehouse_id = parent.warehouse_id
LEFT JOIN Warehouse_Zones wz
       ON w.warehouse_id = wz.warehouse_id AND wz.zone_type = 'COLD_STORAGE'
ORDER BY w.warehouse_id;

-- Q6. Which boxes whose latest ledger stage is SOLD still have unscanned tablet strips inside them, and how many?
-- Category: Multi-table JOIN with latest-stage derived subquery (works before Phase 8 triggers)
SELECT mb.box_serial_code, p.medicine_name,
       COUNT(ss.strip_id) AS unscanned_strips
FROM Medicine_Boxes mb
JOIN Products p ON mb.product_id = p.product_id
JOIN Strip_Serials ss ON mb.box_id = ss.box_id
JOIN (
    SELECT box_id, stage_name
    FROM Ledger_Blocks
    WHERE block_id IN (SELECT MAX(block_id) FROM Ledger_Blocks GROUP BY box_id)
) latest ON mb.box_id = latest.box_id
WHERE latest.stage_name = 'SOLD' AND ss.is_scanned = FALSE
GROUP BY mb.box_serial_code, p.medicine_name
ORDER BY mb.box_serial_code;

-- --- 3.2 GROUP BY and HAVING (4 Queries) ---

-- Q7. Which manufacturing batches have a customer strip-verification scan rate below 50%?
-- Category: GROUP BY + HAVING with FILTER aggregation
SELECT mb.batch_number,
       COUNT(ss.strip_id) AS total_strips,
       COUNT(ss.strip_id) FILTER (WHERE ss.is_scanned = TRUE) AS scanned_strips,
       ROUND(100.0 * COUNT(ss.strip_id) FILTER (WHERE ss.is_scanned = TRUE)
             / COUNT(ss.strip_id), 2) AS scan_rate_pct
FROM Medicine_Boxes mb
JOIN Strip_Serials ss ON mb.box_id = ss.box_id
GROUP BY mb.batch_number
HAVING ROUND(100.0 * COUNT(ss.strip_id) FILTER (WHERE ss.is_scanned = TRUE)
             / COUNT(ss.strip_id), 2) < 50.0
ORDER BY mb.batch_number;

-- Q8. Which suppliers supply 2 or more distinct raw materials, and what are their average and highest unit costs?
-- Category: GROUP BY + HAVING
SELECT s.supplier_name, s.country,
       COUNT(sm.material_id) AS materials_supplied,
       ROUND(AVG(sm.unit_cost), 2) AS avg_unit_cost,
       MAX(sm.unit_cost) AS max_unit_cost
FROM Suppliers s
JOIN Supplier_Materials sm ON s.supplier_id = sm.supplier_id
GROUP BY s.supplier_id, s.supplier_name, s.country
HAVING COUNT(sm.material_id) >= 2
ORDER BY avg_unit_cost DESC;

-- Q9. Which manufacturers have produced more than 100 total tablet strips across all manufactured boxes?
-- Category: GROUP BY + HAVING across 3-table JOIN
SELECT m.factory_name, m.city,
       COUNT(mb.box_id) AS total_boxes,
       SUM(mb.strip_count) AS total_strips_produced
FROM Manufacturers m
JOIN Products p ON m.manufacturer_id = p.manufacturer_id
JOIN Medicine_Boxes mb ON p.product_id = mb.product_id
GROUP BY m.manufacturer_id, m.factory_name, m.city
HAVING SUM(mb.strip_count) > 100
ORDER BY total_strips_produced DESC;

-- Q10. Which cities have received more than 30 medicine boxes at retail pharmacies (AT_PHARMACY stage)?
-- Category: GROUP BY + HAVING with COUNT(DISTINCT ...)
SELECT ph.city,
       COUNT(DISTINCT ph.pharmacy_id) AS active_pharmacies,
       COUNT(DISTINCT lb.box_id) AS boxes_received
FROM Pharmacies ph
JOIN Ledger_Blocks lb ON ph.user_id = lb.actor_user_id
WHERE lb.stage_name = 'AT_PHARMACY'
GROUP BY ph.city
HAVING COUNT(DISTINCT lb.box_id) > 30
ORDER BY boxes_received DESC, ph.city ASC;

-- --- 3.3 Subqueries (4 Queries — Includes Scalar, NOT EXISTS & Correlated Subqueries) ---

-- Q11. Which raw materials have a lowest supplier unit cost above the overall average supplier unit cost?
-- Category: Uncorrelated scalar subquery in HAVING
SELECT rm.material_name, rm.storage_temp_celsius,
       MIN(sm.unit_cost) AS lowest_cost
FROM Raw_Materials rm
JOIN Supplier_Materials sm ON rm.material_id = sm.material_id
GROUP BY rm.material_id, rm.material_name, rm.storage_temp_celsius
HAVING MIN(sm.unit_cost) > (SELECT AVG(unit_cost) FROM Supplier_Materials)
ORDER BY lowest_cost DESC;

-- Q12. Which registered pharmacies have never logged an AT_PHARMACY delivery block in the ledger?
-- Category: Uncorrelated/correlated existence check with NOT EXISTS
SELECT ph.pharmacy_id, ph.pharmacy_name, ph.city, ph.license_id
FROM Pharmacies ph
WHERE NOT EXISTS (
    SELECT 1 FROM Ledger_Blocks lb
    WHERE lb.actor_user_id = ph.user_id
      AND lb.stage_name = 'AT_PHARMACY'
)
ORDER BY ph.pharmacy_id;

-- Q13. Which supplier offers are priced strictly below the average unit cost for that same raw material?
-- Category: Correlated subquery in WHERE and SELECT
SELECT s.supplier_name, rm.material_name, sm.unit_cost,
       ROUND((SELECT AVG(sm2.unit_cost)
              FROM Supplier_Materials sm2
              WHERE sm2.material_id = sm.material_id), 2) AS mat_avg_cost
FROM Supplier_Materials sm
JOIN Suppliers s ON sm.supplier_id = s.supplier_id
JOIN Raw_Materials rm ON sm.material_id = rm.material_id
WHERE sm.unit_cost < (
    SELECT AVG(sm2.unit_cost)
    FROM Supplier_Materials sm2
    WHERE sm2.material_id = sm.material_id
)
ORDER BY rm.material_name, sm.unit_cost;

-- Q14. For each medicine with manufactured boxes, how many total boxes exist and how many have not yet reached the SOLD stage?
-- Category: Correlated subquery inside SELECT list
SELECT p.product_id, p.medicine_name,
       COUNT(mb.box_id) AS total_boxes,
       (SELECT COUNT(*)
        FROM Medicine_Boxes mb2
        WHERE mb2.product_id = p.product_id
          AND NOT EXISTS (
              SELECT 1 FROM Ledger_Blocks lb
              WHERE lb.box_id = mb2.box_id AND lb.stage_name = 'SOLD'
          )) AS unsold_boxes
FROM Products p
JOIN Medicine_Boxes mb ON p.product_id = mb.product_id
GROUP BY p.product_id, p.medicine_name
ORDER BY p.product_id;

-- --- 3.4 Window Functions and CTEs (4 Queries — Includes Recursive CTE) ---

-- Q15. What is the complete multi-level hierarchy of national, regional, and local warehouse depots?
-- Category: Recursive CTE (WITH RECURSIVE) over self-referencing Warehouses
WITH RECURSIVE hub_tree AS (
    SELECT warehouse_id, warehouse_name, city, parent_warehouse_id, 1 AS level,
           warehouse_name::TEXT AS hierarchy_path
    FROM Warehouses
    WHERE parent_warehouse_id IS NULL
    UNION ALL
    SELECT w.warehouse_id, w.warehouse_name, w.city, w.parent_warehouse_id, ht.level + 1,
           ht.hierarchy_path || ' -> ' || w.warehouse_name
    FROM Warehouses w
    JOIN hub_tree ht ON w.parent_warehouse_id = ht.warehouse_id
)
SELECT level, warehouse_name, city, hierarchy_path
FROM hub_tree
ORDER BY level, warehouse_id;

-- Q16. How do medicines rank by boxes received inside each city?
-- Category: Window function RANK() with PARTITION BY
SELECT city, medicine_name, boxes_received, customer_verified_strips,
       RANK() OVER (PARTITION BY city ORDER BY boxes_received DESC) AS city_rank
FROM vw_city_medicine_sales
ORDER BY city, medicine_name;

-- Q17. How many hours elapsed between consecutive supply chain stages for sample boxes 1 and 2?
-- Category: Window function LAG() with PARTITION BY
SELECT box_id, stage_name, block_timestamp,
       ROUND((EXTRACT(EPOCH FROM (
           block_timestamp - LAG(block_timestamp) OVER (PARTITION BY box_id ORDER BY block_id)
       )) / 3600.0)::NUMERIC, 1) AS hours_since_prev_stage
FROM Ledger_Blocks
WHERE box_id IN (1, 2)
ORDER BY box_id, block_id;

-- Q18. What is the daily box production count and running cumulative total across September 2026?
-- Category: Non-recursive CTE + running SUM() OVER window function
WITH daily_production AS (
    SELECT manufactured_date, COUNT(*) AS daily_boxes
    FROM Medicine_Boxes
    GROUP BY manufactured_date
)
SELECT manufactured_date, daily_boxes,
       SUM(daily_boxes) OVER (ORDER BY manufactured_date) AS cumulative_boxes
FROM daily_production
ORDER BY manufactured_date;

-- --- 3.5 Set Operations (4 Queries — UNION, INTERSECT & EXCEPT) ---

-- Q19. What is the combined, deduplicated list of all cities covered by manufacturers, warehouses, or pharmacies?
-- Category: Set operation: UNION
SELECT city FROM Manufacturers
UNION
SELECT city FROM Warehouses
UNION
SELECT city FROM Pharmacies
ORDER BY city;

-- Q20. Which cities have BOTH a GMP-certified manufacturer AND a registered warehouse hub?
-- Category: Set operation: INTERSECT
SELECT city FROM Manufacturers
INTERSECT
SELECT city FROM Warehouses
ORDER BY city;

-- Q21. Which registered medicines in Products have never had a physical box manufactured?
-- Category: Set operation: EXCEPT
SELECT product_id, medicine_name FROM Products
EXCEPT
SELECT p.product_id, p.medicine_name
FROM Products p
JOIN Medicine_Boxes mb ON p.product_id = mb.product_id
ORDER BY product_id;

-- Q22. Which authorized System_Users accounts have never signed a single block in Ledger_Blocks?
-- Category: Set operation: EXCEPT
SELECT user_id, username, role FROM System_Users
EXCEPT
SELECT su.user_id, su.username, su.role
FROM System_Users su
JOIN Ledger_Blocks lb ON su.user_id = lb.actor_user_id
ORDER BY user_id;


-- --- 3.6 Lot Recall and Counterfeit Hotspots (2 Queries - New Tables) --

-- Q23. If raw-material lot LOT-AMOX-2026-001 is contaminated, which medicine
--      boxes and strip serials used that lot, and what is each box's status?
-- Category: Multi-table JOIN through lot bridge table (recall traceability)
SELECT lot_number, lot_status, supplier_name, material_name, medicine_name,
       box_serial_code, batch_number, current_status,
       strip_serial_code, is_scanned
FROM vw_lot_recall_trace
WHERE lot_number = 'LOT-AMOX-2026-001'
ORDER BY box_serial_code, strip_serial_code;

-- Q24. Which pharmacies and cities have the most duplicate strip-verification
--      attempts (counterfeit hotspots)?
-- Category: GROUP BY aggregation over Verification_Attempts log
SELECT pharmacy_name, city, duplicate_attempts, last_attempt_at
FROM vw_counterfeit_hotspots
ORDER BY duplicate_attempts DESC, pharmacy_name;

-- Q24 (supporting listing): every logged verification attempt, newest first.
SELECT attempt_id, strip_serial_code, pharmacy_id, attempted_at, result
FROM Verification_Attempts
ORDER BY attempted_at DESC;

-- ============================================================================
-- PART C: 3 B-TREE PERFORMANCE INDEXES & EXPLAIN (ANALYZE, BUFFERS) TESTS

-- Remove test indexes first to capture clean BEFORE plans
DROP INDEX IF EXISTS idx_ledger_box_id_block_id;
DROP INDEX IF EXISTS idx_strips_box_scanned;
DROP INDEX IF EXISTS idx_boxes_batch_number;
ANALYZE Ledger_Blocks;
ANALYZE Strip_Serials;
ANALYZE Medicine_Boxes;

-- -------------------- INDEX 1: Ledger_Blocks(box_id, block_id) --------------------
DROP INDEX IF EXISTS idx_ledger_box_id_block_id;
DROP INDEX IF EXISTS idx_ledger_box_id;
ANALYZE Ledger_Blocks;

EXPLAIN (ANALYZE, BUFFERS)
SELECT block_id, stage_name, action_details, block_timestamp
FROM Ledger_Blocks
WHERE box_id = 42
ORDER BY block_id;

-- CREATE INDEX:
CREATE INDEX idx_ledger_box_id_block_id
    ON Ledger_Blocks(box_id, block_id);
ANALYZE Ledger_Blocks;

-- AFTER
EXPLAIN (ANALYZE, BUFFERS)
SELECT block_id, stage_name, action_details, block_timestamp
FROM Ledger_Blocks
WHERE box_id = 42
ORDER BY block_id;



-- -------------------- INDEX 2: Strip_Serials(box_id, is_scanned) --------------------
DROP INDEX IF EXISTS idx_strips_box_scanned;
DROP INDEX IF EXISTS idx_strips_box_id;
ANALYZE Strip_Serials;

EXPLAIN (ANALYZE, BUFFERS)
SELECT strip_id, strip_serial_code
FROM Strip_Serials
WHERE box_id = 15 AND is_scanned = FALSE;

CREATE INDEX idx_strips_box_scanned
    ON Strip_Serials(box_id, is_scanned);
ANALYZE Strip_Serials;

EXPLAIN (ANALYZE, BUFFERS)
SELECT strip_id, strip_serial_code
FROM Strip_Serials
WHERE box_id = 15 AND is_scanned = FALSE;
