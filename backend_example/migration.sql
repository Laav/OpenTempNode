-- Optional example schema for migrating from a single shared ingest token
-- to per-device API keys on a PHP/MariaDB backend.
CREATE TABLE IF NOT EXISTS sensor_devices (
  id INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  device_id VARCHAR(48) NOT NULL UNIQUE,
  device_name VARCHAR(100) NULL,
  -- Store SHA-256 hex hash of a random 32-byte (64 hex char) API key — never plaintext.
  api_key_sha256 CHAR(64) NOT NULL,
  -- Optional separate secret for HMAC-only mode (encrypt at rest in production).
  hmac_secret VARCHAR(128) NULL,
  require_hmac TINYINT(1) NOT NULL DEFAULT 0,
  is_active TINYINT(1) NOT NULL DEFAULT 1,
  revoked_at DATETIME NULL,
  last_seen_at DATETIME NULL,
  last_fw_version VARCHAR(32) NULL,
  last_ip VARCHAR(45) NULL,
  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  updated_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Upgrade existing tables created with OTN-1.0.0 / OTN-1.1.x.
-- Idempotent dynamic DDL: runs without error on both MySQL 8 and MariaDB.
SET @otn_col_exists := (
  SELECT COUNT(*)
  FROM INFORMATION_SCHEMA.COLUMNS
  WHERE TABLE_SCHEMA = DATABASE()
    AND TABLE_NAME = 'sensor_devices'
    AND COLUMN_NAME = 'hmac_secret'
);
SET @otn_ddl := IF(
  @otn_col_exists = 0,
  'ALTER TABLE sensor_devices ADD COLUMN hmac_secret VARCHAR(128) NULL AFTER api_key_sha256',
  'SELECT 1'
);
PREPARE otn_stmt FROM @otn_ddl;
EXECUTE otn_stmt;
DEALLOCATE PREPARE otn_stmt;

-- Optional: readings with their own measurement time (OTN-1.5.3+, offline buffer enabled).
-- The primary key makes a repeated delivery of the same measurement harmless.
CREATE TABLE IF NOT EXISTS sensor_readings (
  device_id VARCHAR(48) NOT NULL,
  measured_at DATETIME NOT NULL,           -- UTC
  received_at DATETIME NOT NULL,           -- UTC
  buffered TINYINT(1) NOT NULL DEFAULT 0,
  reading JSON NOT NULL,
  PRIMARY KEY (device_id, measured_at)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Example:
-- INSERT INTO sensor_devices (device_id, device_name, api_key_sha256)
-- VALUES ('12345678', 'Voorbeeld Sensor', SHA2('<PLAATS_GEHEIME_KEY_HIER>', 256));
