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

-- Example:
-- INSERT INTO sensor_devices (device_id, device_name, api_key_sha256)
-- VALUES ('12345678', 'Voorbeeld Sensor', SHA2('<PLAATS_GEHEIME_KEY_HIER>', 256));
