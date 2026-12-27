<?php
declare(strict_types=1);

/**
 * Optional example helper for per-device API key + HMAC-SHA256 verification.
 *
 * Supported authentication modes:
 *   1. Legacy Bearer / X-API-Key (backwards compatible) with optional HMAC signature
 *      over "<timestamp>.<body>" (keeps compatibility with pre-1.2.0 servers).
 *   2. HMAC-only mode (no plaintext Authorization / X-API-Key header transmitted):
 *      uses X-Timestamp + X-Signature computed over "<timestamp>.<device_id>.<body>"
 *      with the device's dedicated `hmac_secret` column (required in hmac_only mode).
 *      Note: <device_id> is the raw `device_id` / JSON `chip_id` (e.g. "12345678"),
 *      WITHOUT the "sensor-" prefix used in the X-Sensor header.
 *
 * Migration modes:
 *   $enforceAuth = false : Checks per-device auth when present; falls back to
 *                          optional shared token during migration.
 *   $enforceAuth = true  : Requires valid, active per-device authentication.
 */
function otn_verify_device_auth(
    PDO $pdo,
    string $deviceId,
    string $rawBody,
    ?string $legacySharedToken = null,
    bool $enforceAuth = false
): array {
    $provided = trim((string)($_SERVER['HTTP_X_API_KEY'] ?? ''));
    $authHeader = $_SERVER['HTTP_AUTHORIZATION'] ?? '';
    if ($authHeader === '' && function_exists('getallheaders')) {
        foreach (getallheaders() as $k => $v) {
            if (strcasecmp($k, 'Authorization') === 0) {
                $authHeader = $v;
                break;
            }
        }
    }
    if ($authHeader !== '' && stripos($authHeader, 'Bearer ') === 0) {
        $provided = trim(substr($authHeader, 7));
    }

    $timestamp = trim((string)($_SERVER['HTTP_X_TIMESTAMP'] ?? ''));
    $signature = strtolower(trim((string)($_SERVER['HTTP_X_SIGNATURE'] ?? '')));

    // Helper to update last-seen metadata after successful authentication.
    $markSeen = static function (PDO $pdo, int $rowId): void {
        $fwVersion = substr($_SERVER['HTTP_X_FW_VERSION'] ?? '', 0, 32);
        $remoteIp = substr($_SERVER['REMOTE_ADDR'] ?? '', 0, 45);
        $upd = $pdo->prepare(
            'UPDATE sensor_devices
             SET last_seen_at = NOW(), last_fw_version = :fw, last_ip = :ip
             WHERE id = :id'
        );
        $upd->execute([':fw' => $fwVersion, ':ip' => $remoteIp, ':id' => $rowId]);
    };

    // Helper to verify HMAC signature.
    // $preferBound = true  -> hmac_only mode expects "<timestamp>.<device_id>.<body>".
    // $preferBound = false -> bearer mode expects legacy "<timestamp>.<body>" (accepts bound format from 1.2.0).
    // Note: replay within the +-300s window should be prevented by the receiving API
    // (e.g. storing recent (device_id, timestamp, signature) tuples or enforcing monotonic timestamps).
    $verifyHmac = static function (string $secret, string $timestamp, string $deviceId, string $rawBody, string $signature, bool $preferBound): bool {
        if ($secret === '' || !ctype_digit($timestamp) || abs(time() - (int)$timestamp) > 300) {
            return false;
        }
        $expectedBound = hash_hmac('sha256', $timestamp . '.' . $deviceId . '.' . $rawBody, $secret);
        $expectedLegacy = hash_hmac('sha256', $timestamp . '.' . $rawBody, $secret);
        if ($preferBound) {
            return hash_equals($expectedBound, $signature);
        }
        return hash_equals($expectedLegacy, $signature) || hash_equals($expectedBound, $signature);
    };

    // 1. HMAC-only mode (no plaintext key sent in headers).
    if ($provided === '' && $signature !== '') {
        $stmt = $pdo->prepare(
            'SELECT id, hmac_secret, is_active, revoked_at
             FROM sensor_devices
             WHERE device_id = :device_id
             LIMIT 1'
        );
        $stmt->execute([':device_id' => $deviceId]);
        $row = $stmt->fetch(PDO::FETCH_ASSOC);

        if (!$row) {
            return ['ok' => false, 'status' => 'unknown_device', 'http_code' => 403];
        }
        if ((int)$row['is_active'] !== 1 || $row['revoked_at'] !== null) {
            return ['ok' => false, 'status' => 'revoked', 'http_code' => 403];
        }
        $secret = (string)($row['hmac_secret'] ?? '');
        if ($secret === '') {
            return ['ok' => false, 'status' => 'hmac_secret_not_configured', 'http_code' => 403];
        }
        if (!$verifyHmac($secret, $timestamp, $deviceId, $rawBody, $signature, true)) {
            return ['ok' => false, 'status' => 'invalid_signature', 'http_code' => 403];
        }
        $markSeen($pdo, (int)$row['id']);
        return ['ok' => true, 'status' => 'verified_hmac_only', 'http_code' => 200];
    }

    // 2. Missing credentials entirely.
    if ($provided === '') {
        if ($enforceAuth || ($legacySharedToken !== null && $legacySharedToken !== '')) {
            return ['ok' => false, 'status' => 'missing_key', 'http_code' => 401];
        }
        return ['ok' => true, 'status' => 'legacy_open', 'http_code' => 200];
    }

    // 3. Check per-device key table first (Bearer / X-API-Key, optionally + HMAC).
    $stmt = $pdo->prepare(
        'SELECT id, api_key_sha256, hmac_secret, require_hmac, is_active, revoked_at
         FROM sensor_devices
         WHERE device_id = :device_id
         LIMIT 1'
    );
    $stmt->execute([':device_id' => $deviceId]);
    $row = $stmt->fetch(PDO::FETCH_ASSOC);

    if ($row) {
        if ((int)$row['is_active'] !== 1 || $row['revoked_at'] !== null) {
            return ['ok' => false, 'status' => 'revoked', 'http_code' => 403];
        }
        if (!hash_equals((string)$row['api_key_sha256'], hash('sha256', $provided))) {
            return ['ok' => false, 'status' => 'invalid_key', 'http_code' => 403];
        }

        if ((int)$row['require_hmac'] === 1 || $signature !== '') {
            // Prefer dedicated hmac_secret when configured so API key is never reused over HTTP.
            $hmacKey = trim((string)($row['hmac_secret'] ?? ''));
            if ($hmacKey === '') {
                $hmacKey = $provided;
            }
            if (!$verifyHmac($hmacKey, $timestamp, $deviceId, $rawBody, $signature, false)) {
                return ['ok' => false, 'status' => 'invalid_signature', 'http_code' => 403];
            }
        }

        $markSeen($pdo, (int)$row['id']);
        return ['ok' => true, 'status' => 'verified_device', 'http_code' => 200];
    }

    // 4. Optional fallback to legacy shared ingest token during migration.
    if (!$enforceAuth && $legacySharedToken !== null && $legacySharedToken !== '') {
        if (hash_equals($legacySharedToken, $provided)) {
            return ['ok' => true, 'status' => 'verified_shared', 'http_code' => 200];
        }
    }

    return ['ok' => false, 'status' => 'unknown_or_invalid', 'http_code' => 403];
}
