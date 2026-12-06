<?php
declare(strict_types=1);
header('Content-Type: application/json; charset=utf-8');
header('Cache-Control: no-store, no-cache, must-revalidate');
$dir = __DIR__ . '/data';
$files = is_dir($dir) ? (glob($dir . '/*.json') ?: []) : [];
$total = count($files);
$latest = null;
$probe = 0;
$karma = 0;
$ble = 0;
$passwords = 0;
if ($total > 0) {
    usort($files, static fn(string $a, string $b): int => filemtime($b) <=> filemtime($a));
    $latest = date('c', filemtime($files[0]));
    $data = json_decode((string)file_get_contents($files[0]), true);
    if (is_array($data)) {
        $probe = count($data['probe'] ?? []);
        $karma = count($data['karma'] ?? []);
        $ble = count($data['ble'] ?? []);
        $passwords = count($data['passwords'] ?? []);
    }
}
echo json_encode([
    'ok' => true,
    'online' => true,
    'files' => $total,
    'latest' => $latest,
    'probe' => $probe,
    'passwords' => $passwords,
    'karma' => $karma,
    'ble' => $ble,
], JSON_UNESCAPED_SLASHES);
