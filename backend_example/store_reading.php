<?php
declare(strict_types=1);

/**
 * Optional example: store a reading once, using the measurement time of the device.
 *
 * OTN-1.5.3+ sends `measured_at` (Unix time, UTC) when the offline buffer is enabled, and may send
 * the same measurement again when an earlier response got lost. Without `measured_at` the time of
 * arrival is used, as before. Call this after otn_verify_device_auth().
 *
 * Returns the HTTP status to answer with: 200 stored (or already known), 422 invalid. The device
 * drops a buffered measurement after 422, so only use it for data that can never be accepted.
 */
function otn_store_reading(PDO $pdo, string $deviceId, array $payload, int $maxAgeDays = 30): int
{
    $now = time();
    $measuredAt = $payload['measured_at'] ?? $now;
    if (!is_int($measuredAt) || $measuredAt > $now + 300 || $measuredAt < $now - $maxAgeDays * 86400) {
        return 422;
    }
    if (!isset($payload['sensordatavalues']) || !is_array($payload['sensordatavalues'])) {
        return 422;
    }
    $stmt = $pdo->prepare(
        'INSERT IGNORE INTO sensor_readings (device_id, measured_at, received_at, buffered, reading)
         VALUES (:device_id, :measured_at, :received_at, :buffered, :reading)'
    );
    $stmt->execute([
        ':device_id' => $deviceId,
        ':measured_at' => gmdate('Y-m-d H:i:s', $measuredAt),
        ':received_at' => gmdate('Y-m-d H:i:s', $now),
        ':buffered' => empty($payload['buffered']) ? 0 : 1,
        ':reading' => json_encode($payload['sensordatavalues'], JSON_THROW_ON_ERROR),
    ]);
    return 200;
}
