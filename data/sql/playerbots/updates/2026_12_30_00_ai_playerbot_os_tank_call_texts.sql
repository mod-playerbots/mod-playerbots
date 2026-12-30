DELETE FROM ai_playerbot_texts WHERE name IN (
    'os_tank_call_low',
    'os_tank_call_low_on_drake',
    'os_tank_call_gift_wave',
    'os_tank_call_torment_wave',
    'os_tank_call_gift_and_torment'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'os_tank_call_low',
    'os_tank_call_low_on_drake',
    'os_tank_call_gift_wave',
    'os_tank_call_torment_wave',
    'os_tank_call_gift_and_torment'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (2025, 'os_tank_call_low', 'you are low', 0, 0, '생명력이 낮습니다', 'tu as peu de vie', 'du hast wenig Leben', '你血量低', '你血量低', 'tienes poca vida', 'tienes poca vida', 'у тебя мало здоровья'),
    (2026, 'os_tank_call_low_on_drake', 'you are low on a drake', 0, 0, '비룡을 상대하는데 생명력이 낮습니다', 'tu as peu de vie face à un drake', 'du hast wenig Leben an einem Drachen', '你在坦幼龙，血量低', '你在坦幼龍，血量低', 'tienes poca vida frente a un draco', 'tienes poca vida frente a un draco', 'на тебе дракон, и у тебя мало здоровья'),
    (2027, 'os_tank_call_gift_wave', 'a wave under Gift of Twilight', 0, 0, '황혼의 선물 중에 용암 파도가 옵니다', 'une vague pendant Don du crépuscule', 'eine Welle während Gabe des Zwielichts', '暮光之赐期间有熔岩波', '暮光之賜期間有熔岩波', 'una ola durante Ofrenda del crepúsculo', 'una ola durante Ofrenda del crepúsculo', 'волна во время действия "Дар Сумерек"'),
    (2028, 'os_tank_call_torment_wave', 'a wave under Twilight Torment', 0, 0, '황혼의 고문 중에 용암 파도가 옵니다', 'une vague pendant Tourment crépusculaire', 'eine Welle während Qual des Zwielichts', '暮光折磨期间有熔岩波', '暮光折磨期間有熔岩波', 'una ola durante Tormento del crepúsculo', 'una ola durante Tormento del crepúsculo', 'волна во время действия "Сумеречная пытка"'),
    (2029, 'os_tank_call_gift_and_torment', 'Gift of Twilight and Twilight Torment', 0, 0, '황혼의 선물과 황혼의 고문', 'Don du crépuscule et Tourment crépusculaire', 'Gabe des Zwielichts und Qual des Zwielichts', '暮光之赐和暮光折磨', '暮光之賜和暮光折磨', 'Ofrenda del crepúsculo y Tormento del crepúsculo', 'Ofrenda del crepúsculo y Tormento del crepúsculo', '"Дар Сумерек" и "Сумеречная пытка"');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('os_tank_call_low', 100),
    ('os_tank_call_low_on_drake', 100),
    ('os_tank_call_gift_wave', 100),
    ('os_tank_call_torment_wave', 100),
    ('os_tank_call_gift_and_torment', 100);
