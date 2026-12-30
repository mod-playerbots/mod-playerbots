DELETE FROM ai_playerbot_texts WHERE name IN (
    'ritual_cannot_find',
    'ritual_not_in_group',
    'ritual_target_is_bot',
    'ritual_target_here',
    'ritual_in_combat',
    'ritual_busy',
    'ritual_stone_summon',
    'ritual_stone_level',
    'ritual_no_soul_shard',
    'ritual_cooldown',
    'ritual_cast_failed',
    'ritual_warlock_summon',
    'ritual_stone_failed',
    'ritual_not_started'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'ritual_cannot_find',
    'ritual_not_in_group',
    'ritual_target_is_bot',
    'ritual_target_here',
    'ritual_in_combat',
    'ritual_busy',
    'ritual_stone_summon',
    'ritual_stone_level',
    'ritual_no_soul_shard',
    'ritual_cooldown',
    'ritual_cast_failed',
    'ritual_warlock_summon',
    'ritual_stone_failed',
    'ritual_not_started'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1980, 'ritual_cannot_find', 'I can''t find %name', 0, 0, '%name 님을 찾을 수 없습니다', 'Je ne trouve pas %name', 'Ich kann %name nicht finden', '我找不到%name', '我找不到%name', 'No encuentro a %name', 'No encuentro a %name', 'Я не могу найти %name'),
    (1981, 'ritual_not_in_group', '%name is not in my group', 0, 0, '%name 님은 제 파티에 없습니다', '%name n''est pas dans mon groupe', '%name ist nicht in meiner Gruppe', '%name不在我的队伍中', '%name不在我的隊伍中', '%name no está en mi grupo', '%name no está en mi grupo', '%name не в моей группе'),
    (1982, 'ritual_target_is_bot', '%name is a bot and cannot accept a summon, use summon instead', 0, 0, '%name 님은 봇이라 소환을 수락할 수 없습니다. 대신 summon을 사용하세요', '%name est un bot et ne peut pas accepter une invocation, utilise plutôt summon', '%name ist ein Bot und kann keine Beschwörung annehmen, nutze stattdessen summon', '%name是机器人，无法接受召唤，请改用summon', '%name是機器人，無法接受召喚，請改用summon', '%name es un bot y no puede aceptar una invocación, usa summon', '%name es un bot y no puede aceptar una invocación, usa summon', '%name — бот и не может принять призыв, используй summon'),
    (1983, 'ritual_target_here', '%name is already here', 0, 0, '%name 님은 이미 여기에 있습니다', '%name est déjà là', '%name ist schon hier', '%name已经在这里了', '%name已經在這裡了', '%name ya está aquí', '%name ya está aquí', '%name уже здесь'),
    (1984, 'ritual_in_combat', 'I am in combat', 0, 0, '저는 전투 중입니다', 'Je suis en combat', 'Ich bin im Kampf', '我正在战斗中', '我正在戰鬥中', 'Estoy en combate', 'Estoy en combate', 'Я в бою'),
    (1985, 'ritual_busy', 'I am already in a ritual', 0, 0, '저는 이미 의식 중입니다', 'Je participe déjà à un rituel', 'Ich nehme schon an einem Ritual teil', '我已经在进行仪式了', '我已經在進行儀式了', 'Ya estoy en un ritual', 'Ya estoy en un ritual', 'Я уже участвую в ритуале'),
    (1986, 'ritual_stone_summon', 'Summoning %name at the meeting stone, one more of us has to click the portal', 0, 0, '만남의 돌에서 %name 님을 소환합니다. 한 명이 더 차원문을 눌러야 합니다', 'J''invoque %name à la pierre de rencontre, il faut qu''un autre clique sur le portail', 'Ich beschwöre %name am Versammlungsstein, noch einer von uns muss das Portal anklicken', '正在用集合石召唤%name，还需要一人点击传送门', '正在用集合石召喚%name，還需要一人點擊傳送門', 'Invocando a %name en la roca de encuentro, falta que otro pulse el portal', 'Invocando a %name en la roca de encuentro, falta que otro haga clic en el portal', 'Призываю %name у камня встреч, еще один из нас должен нажать на портал'),
    (1987, 'ritual_stone_level', 'The meeting stone needs level %level', 0, 0, '만남의 돌은 %level 레벨이 필요합니다', 'La pierre de rencontre exige le niveau %level', 'Für den Versammlungsstein braucht man Stufe %level', '集合石需要等级%level', '集合石需要等級%level', 'La roca de encuentro requiere nivel %level', 'La roca de encuentro requiere nivel %level', 'Для камня встреч нужен уровень %level'),
    (1988, 'ritual_no_soul_shard', 'I need a Soul Shard', 0, 0, '영혼의 조각이 필요합니다', 'Il me faut un fragment d''âme', 'Ich brauche einen Seelensplitter', '我需要一块灵魂碎片', '我需要一塊靈魂裂片', 'Necesito un fragmento de alma', 'Necesito un fragmento de alma', 'Мне нужен осколок души'),
    (1989, 'ritual_cooldown', 'Ritual of Summoning is on cooldown', 0, 0, '소환 의식은 재사용 대기 중입니다', 'Le rituel d''invocation n''est pas encore disponible', 'Ritual der Beschwörung ist noch nicht bereit', '召唤仪式正在冷却', '召喚儀式正在冷卻', 'Ritual de invocación está en tiempo de reutilización', 'Ritual de invocación está en tiempo de reutilización', 'Ритуал призыва еще не готов'),
    (1990, 'ritual_cast_failed', 'I can''t cast Ritual of Summoning here', 0, 0, '여기서는 소환 의식을 시전할 수 없습니다', 'Je ne peux pas lancer le rituel d''invocation ici', 'Ich kann Ritual der Beschwörung hier nicht wirken', '我无法在这里施放召唤仪式', '我無法在這裡施放召喚儀式', 'No puedo lanzar Ritual de invocación aquí', 'No puedo lanzar Ritual de invocación aquí', 'Я не могу использовать ритуал призыва здесь'),
    (1991, 'ritual_warlock_summon', 'Summoning %name, two more of us have to click the portal', 0, 0, '%name 님을 소환합니다. 두 명이 더 차원문을 눌러야 합니다', 'J''invoque %name, il faut que deux autres cliquent sur le portail', 'Ich beschwöre %name, zwei weitere von uns müssen das Portal anklicken', '正在召唤%name，还需要两人点击传送门', '正在召喚%name，還需要兩人點擊傳送門', 'Invocando a %name, faltan otros dos que pulsen el portal', 'Invocando a %name, faltan otros dos que hagan clic en el portal', 'Призываю %name, еще двое из нас должны нажать на портал'),
    (1992, 'ritual_stone_failed', 'I could not use the meeting stone', 0, 0, '만남의 돌을 사용할 수 없었습니다', 'Je n''ai pas pu utiliser la pierre de rencontre', 'Ich konnte den Versammlungsstein nicht benutzen', '我无法使用集合石', '我無法使用集合石', 'No he podido usar la roca de encuentro', 'No pude usar la roca de encuentro', 'Мне не удалось использовать камень встреч'),
    (1993, 'ritual_not_started', 'The summon did not start', 0, 0, '소환이 시작되지 않았습니다', 'L''invocation n''a pas commencé', 'Die Beschwörung hat nicht begonnen', '召唤没有开始', '召喚沒有開始', 'La invocación no ha empezado', 'La invocación no empezó', 'Призыв не начался');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('ritual_cannot_find', 100),
    ('ritual_not_in_group', 100),
    ('ritual_target_is_bot', 100),
    ('ritual_target_here', 100),
    ('ritual_in_combat', 100),
    ('ritual_busy', 100),
    ('ritual_stone_summon', 100),
    ('ritual_stone_level', 100),
    ('ritual_no_soul_shard', 100),
    ('ritual_cooldown', 100),
    ('ritual_cast_failed', 100),
    ('ritual_warlock_summon', 100),
    ('ritual_stone_failed', 100),
    ('ritual_not_started', 100);
