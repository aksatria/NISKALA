<?php
declare(strict_types=1);

// Prevent direct access when PHP is configured to serve this helper.
if (realpath($_SERVER['SCRIPT_FILENAME'] ?? '') === __FILE__) {
    http_response_code(404);
    exit;
}

// Credentials stay outside version control and are loaded only by PHP.
$configFile = __DIR__ . '/config.php';
if (is_file($configFile)) {
    require_once $configFile;
}

function niskala_session_start(): void
{
    if (session_status() === PHP_SESSION_ACTIVE) {
        return;
    }
    $secure = (!empty($_SERVER['HTTPS']) && $_SERVER['HTTPS'] !== 'off')
        || (($_SERVER['HTTP_X_FORWARDED_PROTO'] ?? '') === 'https');
    session_set_cookie_params([
        'lifetime' => 0,
        'path' => '/',
        'secure' => $secure,
        'httponly' => true,
        'samesite' => 'Strict',
    ]);
    session_name('niskala_dashboard');
    session_start();
}

function niskala_csrf_token(): string
{
    niskala_session_start();
    if (empty($_SESSION['csrf'])) {
        $_SESSION['csrf'] = bin2hex(random_bytes(32));
    }
    return $_SESSION['csrf'];
}

function niskala_csrf_valid(?string $token): bool
{
    niskala_session_start();
    return is_string($token)
        && isset($_SESSION['csrf'])
        && hash_equals($_SESSION['csrf'], $token);
}

function niskala_client_ip(): string
{
    return (string)($_SERVER['REMOTE_ADDR'] ?? 'unknown');
}

function niskala_login_rate_limit(bool $increment = false, int $maxAttempts = 5, int $windowSeconds = 600): array
{
    $dir = __DIR__ . '/data';
    if (!is_dir($dir)) {
        @mkdir($dir, 0770, true);
    }
    $file = $dir . '/.login_' . hash('sha256', niskala_client_ip());
    $now = time();
    $state = ['start' => $now, 'count' => 0];
    $fp = @fopen($file, 'c+');
    if ($fp === false) {
        return ['allowed' => true, 'remaining' => $maxAttempts, 'retry_after' => 0];
    }
    try {
        if (!flock($fp, LOCK_EX)) {
            return ['allowed' => true, 'remaining' => $maxAttempts, 'retry_after' => 0];
        }
        $raw = stream_get_contents($fp);
        $loaded = json_decode((string)$raw, true);
        if (is_array($loaded) && isset($loaded['start'], $loaded['count'])
            && ($now - (int)$loaded['start']) <= $windowSeconds) {
            $state = ['start' => (int)$loaded['start'], 'count' => (int)$loaded['count']];
        } else {
            $state = ['start' => $now, 'count' => 0];
        }
        $allowed = $state['count'] < $maxAttempts;
        if ($increment && $allowed) {
            $state['count']++;
            ftruncate($fp, 0);
            rewind($fp);
            fwrite($fp, json_encode($state));
            fflush($fp);
        }
        $retry = $allowed ? 0 : max(0, $windowSeconds - ($now - $state['start']));
        return [
            'allowed' => $allowed,
            'remaining' => max(0, $maxAttempts - $state['count']),
            'retry_after' => $retry,
        ];
    } finally {
        flock($fp, LOCK_UN);
        fclose($fp);
    }
}

function niskala_is_logged_in(): bool
{
    niskala_session_start();
    if (empty($_SESSION['dashboard_user'])) {
        return false;
    }
    $last = (int)($_SESSION['last_seen'] ?? 0);
    if ($last > 0 && time() - $last > 1800) {
        $_SESSION = [];
        session_regenerate_id(true);
        return false;
    }
    $_SESSION['last_seen'] = time();
    return true;
}

function niskala_login(string $username, string $password): bool
{
    niskala_session_start();
    if (!defined('DASHBOARD_USER') || !defined('DASHBOARD_PASSWORD_HASH')) {
        return false;
    }
    if (!hash_equals((string)DASHBOARD_USER, $username)) {
        return false;
    }
    if (!password_verify($password, (string)DASHBOARD_PASSWORD_HASH)) {
        return false;
    }
    session_regenerate_id(true);
    $_SESSION['dashboard_user'] = DASHBOARD_USER;
    $_SESSION['last_seen'] = time();
    $_SESSION['csrf'] = bin2hex(random_bytes(32));
    return true;
}

function niskala_logout(): void
{
    niskala_session_start();
    $_SESSION = [];
    if (ini_get('session.use_cookies')) {
        $params = session_get_cookie_params();
        setcookie(session_name(), '', [
            'expires' => time() - 42000,
            'path' => $params['path'],
            'domain' => $params['domain'],
            'secure' => (bool)$params['secure'],
            'httponly' => (bool)$params['httponly'],
            'samesite' => 'Strict',
        ]);
    }
    session_destroy();
}
