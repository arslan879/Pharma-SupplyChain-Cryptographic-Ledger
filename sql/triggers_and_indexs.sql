-- ============================================================================
-- FILE 2: 02_triggers_and_indexes.sql
-- ============================================================================

CREATE EXTENSION IF NOT EXISTS pgcrypto;

-- 1. Enforce Strip Count Limit (Prevents inserting more strips than box strip_count)
CREATE OR REPLACE FUNCTION fn_enforce_strip_limit()
RETURNS TRIGGER AS $$
DECLARE
    v_max_strips INT;
    v_current_strips INT;
BEGIN
    SELECT strip_count INTO v_max_strips FROM Medicine_Boxes WHERE box_id = NEW.box_id;
    SELECT COUNT(*) INTO v_current_strips FROM Strip_Serials WHERE box_id = NEW.box_id;

    IF v_current_strips >= v_max_strips THEN
        RAISE EXCEPTION 'BUSINESS RULE VIOLATION: Box ID % already has % of % strips registered.',
            NEW.box_id, v_current_strips, v_max_strips;
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER trg_enforce_strip_limit
BEFORE INSERT ON Strip_Serials
FOR EACH ROW
EXECUTE FUNCTION fn_enforce_strip_limit();

-- 2. One-Time Customer Scan Lock (Anti-Cloning Protection)
CREATE OR REPLACE FUNCTION fn_anti_cloning_lock()
RETURNS TRIGGER AS $$
BEGIN
    IF OLD.is_scanned = TRUE THEN
        RAISE EXCEPTION 'COUNTERFEIT ALERT: Strip % was already verified at %. Duplicate scan blocked.',
            OLD.strip_serial_code, OLD.scanned_at;
    END IF;

    IF NEW.is_scanned = TRUE AND OLD.is_scanned = FALSE THEN
        NEW.scanned_at := COALESCE(NEW.scanned_at, CURRENT_TIMESTAMP);
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER trg_anti_cloning_lock
BEFORE UPDATE ON Strip_Serials
FOR EACH ROW
EXECUTE FUNCTION fn_anti_cloning_lock();

-- 3. Full Hash-Chain Audit & Validation Trigger (Catches Case 1 & Case 2 Tampering)
CREATE OR REPLACE FUNCTION fn_validate_hash_chain()
RETURNS TRIGGER AS $$
DECLARE
    v_last_hash VARCHAR(64);
    v_genesis_hash CONSTANT VARCHAR(64) := REPEAT('0', 64);
    v_expected_curr_hash VARCHAR(64);
    v_broken_block INT;
    v_reason TEXT;
BEGIN
    -- A. Audit ALL existing blocks for this box first
    WITH history_audit AS (
        SELECT 
            block_id,
            previous_hash,
            current_hash,
            COALESCE(LAG(current_hash) OVER (ORDER BY block_id), v_genesis_hash) AS expected_prev,
            encode(digest(box_id::TEXT || stage_name || action_details || previous_hash, 'sha256'), 'hex') AS expected_curr
        FROM Ledger_Blocks
        WHERE box_id = NEW.box_id
    )
    SELECT 
        block_id,
        CASE 
            WHEN current_hash <> expected_curr THEN 'Block data altered (hash mismatch)'
            WHEN previous_hash <> expected_prev THEN 'Chain link broken (previous_hash does not match prior block)'
        END
    INTO v_broken_block, v_reason
    FROM history_audit
    WHERE current_hash <> expected_curr OR previous_hash <> expected_prev
    ORDER BY block_id
    LIMIT 1;

    IF v_broken_block IS NOT NULL THEN
        RAISE EXCEPTION 'TAMPER ALARM at Block ID % for Box ID %: %',
            v_broken_block, NEW.box_id, v_reason;
    END IF;

    -- B. Verify incoming block's previous_hash matches the latest block
    SELECT current_hash INTO v_last_hash
    FROM Ledger_Blocks
    WHERE box_id = NEW.box_id
    ORDER BY block_id DESC
    LIMIT 1;

    IF v_last_hash IS NULL THEN
        IF NEW.previous_hash <> v_genesis_hash THEN
            RAISE EXCEPTION 'CHAIN ERROR: Genesis block for Box ID % must use 64 zeros as previous_hash.', NEW.box_id;
        END IF;
    ELSE
        IF NEW.previous_hash <> v_last_hash THEN
            RAISE EXCEPTION 'CHAIN INTEGRITY VIOLATION: Expected previous_hash %, got %.', v_last_hash, NEW.previous_hash;
        END IF;
    END IF;

    -- C. Verify incoming block's own SHA-256 hash matches its full payload
    v_expected_curr_hash := encode(digest(NEW.box_id::TEXT || NEW.stage_name || NEW.action_details || NEW.previous_hash, 'sha256'), 'hex');
    IF NEW.current_hash <> v_expected_curr_hash THEN
        RAISE EXCEPTION 'HASH MISMATCH ALARM: Incoming current_hash does not match SHA-256 of block data.';
    END IF;

    -- D. Auto-sync Medicine_Boxes current_status
    IF NEW.stage_name IN ('MANUFACTURED', 'IN_TRANSIT', 'WAREHOUSE_STORED', 'AT_PHARMACY', 'SOLD') THEN
        UPDATE Medicine_Boxes
        SET current_status = NEW.stage_name
        WHERE box_id = NEW.box_id;
    END IF;

    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER trg_validate_hash_chain
BEFORE INSERT ON Ledger_Blocks
FOR EACH ROW
EXECUTE FUNCTION fn_validate_hash_chain();

-- 4. Stored Function: Public Explorer Strip Verification
CREATE OR REPLACE FUNCTION fn_verify_strip_and_get_box(p_strip_code VARCHAR, p_customer_id INT DEFAULT NULL)
RETURNS TABLE (
    box_id INT,
    box_serial_code VARCHAR,
    medicine_name VARCHAR,
    batch_number VARCHAR,
    current_status VARCHAR,
    verified_timestamp TIMESTAMP
) AS $$
DECLARE
    v_box_id INT;
    v_scan_time TIMESTAMP;
BEGIN
    UPDATE Strip_Serials
    SET is_scanned = TRUE,
        customer_id = COALESCE(p_customer_id, customer_id)
    WHERE strip_serial_code = p_strip_code
    RETURNING Strip_Serials.box_id, Strip_Serials.scanned_at INTO v_box_id, v_scan_time;

    IF v_box_id IS NULL THEN
        RAISE EXCEPTION 'INVALID SERIAL: Strip code % does not exist in system.', p_strip_code;
    END IF;

    RETURN QUERY
    SELECT mb.box_id, mb.box_serial_code, p.medicine_name, mb.batch_number, mb.current_status, v_scan_time
    FROM Medicine_Boxes mb
    JOIN Products p ON mb.product_id = p.product_id
    WHERE mb.box_id = v_box_id;
END;
$$ LANGUAGE plpgsql;

-- 5. Stored Function: On-Demand Cryptographic Chain & Tail-Block Audit
CREATE OR REPLACE FUNCTION fn_audit_ledger_integrity(p_box_id INT DEFAULT NULL)
RETURNS TABLE (
    block_id INT,
    box_id INT,
    stage_name VARCHAR,
    integrity_status TEXT
) AS $$
BEGIN
    RETURN QUERY
    WITH chain_check AS (
        SELECT 
            lb.block_id,
            lb.box_id,
            lb.stage_name,
            lb.previous_hash,
            lb.current_hash,
            COALESCE(LAG(lb.current_hash) OVER (PARTITION BY lb.box_id ORDER BY lb.block_id), REPEAT('0', 64)) AS expected_prev,
            encode(digest(lb.box_id::TEXT || lb.stage_name || lb.action_details || lb.previous_hash, 'sha256'), 'hex') AS recalculated_hash
        FROM Ledger_Blocks lb
        WHERE p_box_id IS NULL OR lb.box_id = p_box_id
    )
    SELECT 
        cc.block_id,
        cc.box_id,
        cc.stage_name,
        CASE 
            WHEN cc.current_hash <> cc.recalculated_hash THEN 'TAMPER ALARM: Block data altered!'
            WHEN cc.previous_hash <> cc.expected_prev THEN 'CHAIN BROKEN: Previous hash link invalid!'
            ELSE 'VERIFIED OK'
        END AS integrity_status
    FROM chain_check cc
    ORDER BY cc.box_id, cc.block_id;
END;
$$ LANGUAGE plpgsql;

-- 6. B-Tree Performance Indexes
CREATE INDEX idx_boxes_serial ON Medicine_Boxes(box_serial_code);
CREATE INDEX idx_boxes_batch ON Medicine_Boxes(batch_number);
CREATE INDEX idx_strips_serial ON Strip_Serials(strip_serial_code);
CREATE INDEX idx_strips_box_id ON Strip_Serials(box_id);
CREATE INDEX idx_ledger_box_id ON Ledger_Blocks(box_id);
CREATE INDEX idx_ledger_current_hash ON Ledger_Blocks(current_hash);