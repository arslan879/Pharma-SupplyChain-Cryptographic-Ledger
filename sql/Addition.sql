-- STEP 1: Drop both indexes (run these 3 lines together, no screenshot)
DROP INDEX IF EXISTS idx_strips_box_scanned;
DROP INDEX IF EXISTS idx_strips_box_id;
ANALYZE Strip_Serials;

-- STEP 2: BEFORE (run only this EXPLAIN, screenshot the Data Output)
EXPLAIN (ANALYZE, BUFFERS)
SELECT strip_id, strip_serial_code
FROM Strip_Serials
WHERE box_id = 15 AND is_scanned = FALSE;

-- STEP 3: Create the new index (run these 2 lines together, no screenshot)
CREATE INDEX idx_strips_box_scanned
    ON Strip_Serials(box_id, is_scanned);
ANALYZE Strip_Serials;

-- STEP 4: AFTER (run only this EXPLAIN, screenshot the Data Output)
EXPLAIN (ANALYZE, BUFFERS)
SELECT strip_id, strip_serial_code
FROM Strip_Serials
WHERE box_id = 15 AND is_scanned = FALSE;