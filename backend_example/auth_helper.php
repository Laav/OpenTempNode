<?php
declare(strict_types=1);

/**
 * Optional example helper for per-device API key + HMAC-SHA256 verification.
 *
 * Migration modes:
 *   $enforceAuth = false : Checks per-device key when present; falls back to
 *                          optional shared token during migration.
 *   $enforceAuth = true  : Requires a valid, active per-device API key.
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

    if ($provided === '') {
        if ($enforceAuth || ($legacySharedToken !== null && $legacySharedToken !== '')) {
            return ['ok' => false, 'status' => 'missing_key', 'http_code' => 401];
        }
        return ['ok' => true, 'status' => 'legacy_open', 'http_code' => 200];
    }

    // 1. Check per-device key table first.
    $stmt = $pdo->prepare(
        'SELECT id, api_key_sha256, require_hmac, is_active, revoked_at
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

        $timestamp = $_SERVER['HTTP_X_TIMESTAMP'] ?? '';
        $signature = $_SERVER['HTTP_X_SIGNATURE'] ?? '';
        if ((int)$row['require_hmac'] === 1 || $signature !== '') {
            if (!ctype_digit($timestamp) || abs(time() - (int)$timestamp) > 300) {
                return ['ok' => false, 'status' => 'invalid_timestamp', 'http_code' => 403];
            }
            $expectedSig = hash_hmac('sha256', $timestamp . '.' . $rawBody, $provided);
            if (!hash_equals($expectedSig, strtolower($signature))) {
                return ['ok' => false, 'status' => 'invalid_signature', 'http_code' => 403];
            }
        }

        $fwVersion = substr($_SERVER['HTTP_X_FW_VERSION'] ?? '', 0, 32);
        $remoteIp = substr($_SERVER['REMOTE_ADDR'] ?? '', 0, 45);
        $upd = $pdo->prepare(
            'UPDATE sensor_devices
             SET last_seen_at = NOW(), last_fw_version = :fw, last_ip = :ip
             WHERE id = :id'
        );
        $upd->execute([':fw' => $fwVersion, ':ip' => $remoteIp, ':id' => $row['id']]);
        return ['ok' => true, 'status' => 'verified_device', 'http_code' => 200];
    }

    // 2. Optional fallback to legacy shared ingest token during migration.
    if (!$enforceAuth && $legacySharedToken !== null && $legacySharedToken !== '') {
        if (hash_equals($legacySharedToken, $provided)) {
            return ['ok' => true, 'status' => 'verified_shared', 'http_code' => 200];
        }
    }

    return ['ok' => false, 'status' => 'unknown_or_invalid', 'http_code' => 403];
}
