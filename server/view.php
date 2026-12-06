<?php
declare(strict_types=1);
require_once __DIR__ . '/auth.php';

$dir = __DIR__ . '/data';
$files = [];
if (is_dir($dir)) {
    $files = glob($dir . '/*.json') ?: [];
    usort($files, static fn(string $a, string $b): int => filemtime($b) <=> filemtime($a));
}

$error = '';
$notice = '';
$loggedIn = niskala_is_logged_in();

if ($_SERVER['REQUEST_METHOD'] === 'POST' && isset($_POST['action'])) {
    $action = (string)$_POST['action'];
    if ($action === 'login') {
        $limit = niskala_login_rate_limit(false);
        if (!$limit['allowed']) {
            http_response_code(429);
            $error = 'Terlalu banyak percobaan. Coba lagi dalam ' . (int)$limit['retry_after'] . ' detik.';
        } else {
            niskala_login_rate_limit(true);
            $user = trim((string)($_POST['username'] ?? ''));
            $pass = (string)($_POST['password'] ?? '');
            if (niskala_login($user, $pass)) {
                header('Location: view.php', true, 303);
                exit;
            }
            http_response_code(401);
            $error = 'Username atau password salah.';
        }
    } elseif ($action === 'logout') {
        if (!niskala_csrf_valid((string)($_POST['csrf'] ?? ''))) {
            http_response_code(403);
            $error = 'Token keamanan tidak valid.';
        } else {
            niskala_logout();
            header('Location: view.php', true, 303);
            exit;
        }
    } elseif ($action === 'clear') {
        if (!$loggedIn) {
            http_response_code(401);
            $error = 'Sesi login diperlukan.';
        } elseif (!niskala_csrf_valid((string)($_POST['csrf'] ?? ''))) {
            http_response_code(403);
            $error = 'Token keamanan tidak valid.';
        } else {
            $deleted = 0;
            foreach ($files as $file) {
                if (@unlink($file)) {
                    $deleted++;
                }
            }
            header('Location: view.php?deleted=' . $deleted, true, 303);
            exit;
        }
    }
}

$loggedIn = niskala_is_logged_in();
if (!$loggedIn) {
    $loginConfigured = defined('DASHBOARD_USER') && defined('DASHBOARD_PASSWORD_HASH')
        && DASHBOARD_PASSWORD_HASH !== '';
    http_response_code($error === '' ? 200 : 401);
    ?>
<!doctype html>
<html lang="id"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="robots" content="noindex,nofollow,noarchive"><title>Login ? NISKALA Dashboard</title>
<style>
:root{--bg:#070a0f;--panel:#101722;--line:rgba(255,255,255,.1);--text:#e8edf4;--muted:#91a0b2;--green:#00e676;--red:#ff6675}
*{box-sizing:border-box;margin:0;padding:0}body{min-height:100vh;display:grid;place-items:center;padding:22px;background:radial-gradient(circle at 15% 0,rgba(0,230,118,.1),transparent 40%),var(--bg);color:var(--text);font-family:system-ui,-apple-system,Segoe UI,sans-serif}form{width:min(100%,390px);background:linear-gradient(180deg,#101722,#0c121b);border:1px solid var(--line);border-radius:18px;padding:28px;box-shadow:0 24px 80px rgba(0,0,0,.45)}.brand{font-size:23px;font-weight:900;letter-spacing:2px}.brand span{color:var(--green)}h1{font-size:18px;margin:16px 0 4px}p{font-size:13px;color:var(--muted);line-height:1.6}label{display:block;margin-top:18px;color:#dfe7f0;font-size:12px;font-weight:800}input{width:100%;margin-top:6px;padding:11px 12px;border-radius:9px;border:1px solid var(--line);background:#070d13;color:var(--text);font-size:14px;outline:none}input:focus{border-color:rgba(0,230,118,.55);box-shadow:0 0 0 3px rgba(0,230,118,.08)}button{width:100%;margin-top:20px;padding:11px 14px;border:0;border-radius:9px;background:var(--green);color:#04140b;font-weight:900;cursor:pointer}.msg{margin-top:16px;padding:10px 12px;border-radius:9px;font-size:12px;line-height:1.5}.err{color:#ffd8dc;background:rgba(255,102,117,.1);border:1px solid rgba(255,102,117,.3)}.warn{color:#ffe6ad;background:rgba(255,202,40,.08);border:1px solid rgba(255,202,40,.25)}.foot{margin-top:18px;font-size:11px;color:#6f7e90;text-align:center}.foot a{color:var(--green)}
</style></head><body>
<form method="post" autocomplete="on">
  <input type="hidden" name="action" value="login">
  <div class="brand">NIS<span>KALA</span></div>
  <h1>Dashboard privat</h1>
  <p>Area ini berisi data pengujian. Masuk dengan akun administrator yang telah dikonfigurasi.</p>
  <?php if ($error !== ''): ?><div class="msg err"><?= htmlspecialchars($error, ENT_QUOTES, 'UTF-8') ?></div><?php endif; ?>
  <?php if (!$loginConfigured): ?><div class="msg warn">Login belum dikonfigurasi. Isi <code>DASHBOARD_USER</code> dan <code>DASHBOARD_PASSWORD_HASH</code> pada <code>config.php</code> di server.</div><?php endif; ?>
  <label for="username">Username</label>
  <input id="username" name="username" type="text" required maxlength="64" autocomplete="username">
  <label for="password">Password</label>
  <input id="password" name="password" type="password" required maxlength="256" autocomplete="current-password">
  <button type="submit" <?= $loginConfigured ? '' : 'disabled' ?>>Masuk</button>
  <div class="foot"><a href="index.html">Kembali ke website</a></div>
</form>
</body></html>
    <?php
    exit;
}

$latest = null;
$latestFile = '';
if ($files !== []) {
    $latestFile = basename($files[0]);
    $latest = json_decode((string)file_get_contents($files[0]), true);
    if (!is_array($latest)) {
        $latest = [];
    }
}
function e($s): string { return htmlspecialchars((string)$s, ENT_QUOTES, 'UTF-8'); }
function rssi_bar($rssi): string {
    $pct = max(0, min(100, ((int)$rssi + 90) / 60 * 100));
    $col = $pct > 66 ? '#00e676' : ($pct > 33 ? '#ffca28' : '#ff5252');
    return '<div style="background:#333;border-radius:3px;height:6px;width:80px"><div style="background:'.$col.';height:6px;width:'.$pct.'%;border-radius:3px"></div></div>';
}
function trend_chart(array $files): string {
    $recent = array_slice(array_reverse($files), -15);
    $data = [];
    foreach ($recent as $file) {
        $json = json_decode((string)file_get_contents($file), true);
        $data[] = is_array($json) ? count($json['probe'] ?? []) : 0;
    }
    if ($data === []) {
        $data = [0];
    }
    $max = max(1, max($data));
    $w = 300; $h = 80; $gap = 4;
    $bw = ($w - $gap * (count($data) - 1)) / max(1, count($data));
    $svg = '<svg width="100%" viewBox="0 0 '.$w.' '.$h.'" style="background:#1b1e24;border-radius:8px">';
    foreach ($data as $i => $value) {
        $bh = ($value / $max) * ($h - 20);
        $x = $i * ($bw + $gap);
        $y = $h - 20 - $bh;
        $svg .= '<rect x="'.round($x, 2).'" y="'.round($y, 2).'" width="'.round($bw, 2).'" height="'.round($bh, 2).'" fill="#00e676"></rect>';
    }
    return $svg . '</svg>';
}
$csrf = niskala_csrf_token();
$deleted = isset($_GET['deleted']) ? max(0, (int)$_GET['deleted']) : null;
?>
<!DOCTYPE html>
<html lang="id"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta http-equiv="refresh" content="5"><meta name="robots" content="noindex,nofollow,noarchive">
<title>NISKALA Cloud Data</title>
<style>
body{font-family:system-ui,sans-serif;background:#0f1115;color:#e6e6e6;margin:0;padding:16px}h1{color:#00e676;font-size:20px;margin:0 0 4px}h2{color:#4da3ff;font-size:16px;margin:18px 0 8px}.sub{color:#9aa0a6;font-size:12px;margin:0 0 12px}.card{background:#1b1e24;border-radius:10px;padding:12px;margin:10px 0}table{width:100%;border-collapse:collapse;background:#1b1e24;border-radius:10px;overflow:hidden}th,td{padding:8px 10px;border-bottom:1px solid #2a2f38;text-align:left;font-size:13px}th{background:#22262e;color:#cfd6dd}tr:last-child td{border-bottom:none}.badge{display:inline-block;padding:2px 8px;border-radius:12px;font-size:11px;font-weight:bold}.ok{background:#123a1e;color:#00e676}.fail{background:#3a1212;color:#ff5252}.unknown{background:#333;color:#ccc}a{color:#4da3ff;text-decoration:none}.btn-danger{display:inline-block;border:0;background:#b3261e;color:#fff;padding:8px 14px;border-radius:8px;font-weight:bold;font-size:13px;cursor:pointer}.logout{background:#26303c;color:#dce6f2}.notice{background:#123a1e;color:#9ff3be;border:1px solid #1f6b3a;padding:9px 12px;border-radius:8px;margin:8px 0;font-size:12px}ul{list-style:none;padding:0;margin:0}li{padding:6px 0;border-bottom:1px solid #222;font-size:13px}
</style></head><body>
<h1>NISKALA Cloud Data</h1>
<div class="sub">Auto-refresh 5 detik &middot; Total file: <?= count($files) ?> &middot; Login: <b><?= e($_SESSION['dashboard_user'] ?? 'admin') ?></b></div>
<?php if ($deleted !== null): ?><div class="notice"><?= $deleted ?> file data berhasil dihapus.</div><?php endif; ?>
<form method="post" style="display:inline;margin-right:8px"><input type="hidden" name="action" value="logout"><input type="hidden" name="csrf" value="<?= e($csrf) ?>"><button class="btn-danger logout" type="submit">Logout</button></form>
<?php if ($files !== []): ?><form method="post" style="display:inline" onsubmit="return confirm('Hapus semua data?')"><input type="hidden" name="action" value="clear"><input type="hidden" name="csrf" value="<?= e($csrf) ?>"><button class="btn-danger" type="submit">Hapus Semua</button></form><?php endif; ?>

<?php if ($latest !== null): ?>
<div class="card"><div><b>Sync terbaru:</b> <?= e($latestFile) ?></div><div><b>Device:</b> <?= e($latest['device'] ?? '-') ?> &middot; <b>MAC:</b> <?= e($latest['mac'] ?? '-') ?> &middot; <b>Uptime:</b> <?= e($latest['uptime'] ?? '-') ?>s</div></div>
<h2>Grafik Tren Probe</h2><?= trend_chart($files) ?>
<h2>Probe (<?= count($latest['probe'] ?? []) ?>)</h2>
<?php if (!empty($latest['probe'])): ?><table><tr><th>MAC</th><th>RSSI</th><th>Sinyal</th><th>SSID</th></tr><?php foreach($latest['probe'] as $p): ?><tr><td><?= e($p['mac'] ?? '-') ?></td><td><?= e($p['rssi'] ?? '-') ?></td><td><?= rssi_bar((int)($p['rssi'] ?? -90)) ?></td><td><?= e($p['ssid'] ?? '-') ?></td></tr><?php endforeach; ?></table><?php else: ?><p class="sub">Tidak ada data probe.</p><?php endif; ?>
<h2>Karma (<?= count($latest['karma'] ?? []) ?>)</h2>
<?php if (!empty($latest['karma'])): ?><table><tr><th>SSID</th><th>Probe count</th><th>Auth count</th></tr><?php foreach($latest['karma'] as $k): ?><tr><td><?= e($k['ssid'] ?? '-') ?></td><td><?= e($k['probe_count'] ?? '-') ?></td><td><?= e($k['auth_count'] ?? '-') ?></td></tr><?php endforeach; ?></table><?php else: ?><p class="sub">Tidak ada data karma.</p><?php endif; ?>
<h2>Passwords (<?= count($latest['passwords'] ?? []) ?>)</h2>
<?php if (!empty($latest['passwords'])): ?><table><tr><th>Email/Username</th><th>Password</th><th>Status</th></tr><?php foreach($latest['passwords'] as $pw): $v = $pw['verified'] ?? ''; ?><tr><td><?= e($pw['email'] ?? '-') ?></td><td><?= e($pw['password'] ?? '-') ?></td><td><?php if($v === '1') echo '<span class="badge ok">OK</span>'; elseif($v === '0') echo '<span class="badge fail">XX</span>'; else echo '<span class="badge unknown">?</span>'; ?></td></tr><?php endforeach; ?></table><?php else: ?><p class="sub">Tidak ada data password.</p><?php endif; ?>
<h2>BLE Scan (<?= count($latest['ble'] ?? []) ?>)</h2>
<?php if (!empty($latest['ble'])): ?><table><tr><th>MAC</th><th>RSSI</th><th>Nama</th></tr><?php foreach($latest['ble'] as $b): ?><tr><td><?= e($b['mac'] ?? '-') ?></td><td><?= e($b['rssi'] ?? '-') ?></td><td><?= e($b['name'] ?? '-') ?></td></tr><?php endforeach; ?></table><?php else: ?><p class="sub">Tidak ada data BLE.</p><?php endif; ?>
<?php else: ?><p>Tidak ada data tersimpan.</p><?php endif; ?>
<h2>Riwayat File</h2><?php if ($files !== []): ?><ul><?php foreach($files as $file): ?><li><?= e(basename($file)) ?> &middot; <?= date('Y-m-d H:i:s', filemtime($file)) ?></li><?php endforeach; ?></ul><?php else: ?><p class="sub">Kosong.</p><?php endif; ?>
</body></html>
