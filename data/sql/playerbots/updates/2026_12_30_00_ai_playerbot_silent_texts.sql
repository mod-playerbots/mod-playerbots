DELETE FROM ai_playerbot_texts WHERE name IN (
    'silent_on',
    'silent_off',
    'silent_usage'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'silent_on',
    'silent_off',
    'silent_usage'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (2025, 'silent_on', 'Silent mode is on.', 0, 0, '조용히 모드가 켜졌습니다.', 'Le mode silencieux est activé.', 'Der Stumm-Modus ist an.', '静默模式已开启。', '靜默模式已開啟。', 'El modo silencioso está activado.', 'El modo silencioso está activado.', 'Тихий режим включён.'),
    (2026, 'silent_off', 'Silent mode is off.', 0, 0, '조용히 모드가 꺼졌습니다.', 'Le mode silencieux est désactivé.', 'Der Stumm-Modus ist aus.', '静默模式已关闭。', '靜默模式已關閉。', 'El modo silencioso está desactivado.', 'El modo silencioso está desactivado.', 'Тихий режим выключен.'),
    (2027, 'silent_usage', 'Usage: silent on, silent off or silent ?', 0, 0, '사용법: silent on, silent off 또는 silent ?', 'Utilisation : silent on, silent off ou silent ?', 'Verwendung: silent on, silent off oder silent ?', '用法：silent on、silent off 或 silent ?', '用法：silent on、silent off 或 silent ?', 'Uso: silent on, silent off o silent ?', 'Uso: silent on, silent off o silent ?', 'Использование: silent on, silent off или silent ?');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('silent_on', 100),
    ('silent_off', 100),
    ('silent_usage', 100);
