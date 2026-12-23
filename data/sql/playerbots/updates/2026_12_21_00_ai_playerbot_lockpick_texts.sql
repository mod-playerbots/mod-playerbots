DELETE FROM ai_playerbot_texts WHERE name IN (
    'lockpick_nothing_to_pick',
    'lockpick_skill_too_low',
    'lockpick_failed'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'lockpick_nothing_to_pick',
    'lockpick_skill_too_low',
    'lockpick_failed'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1972, 'lockpick_nothing_to_pick', 'Nothing here I can pick.', 0, 0, '여기에는 제가 딸 수 있는 자물쇠가 없습니다.', 'Il n''y a rien ici que je puisse crocheter.', 'Hier gibt es nichts, was ich knacken kann.', '这里没有我能撬开的锁。', '這裡沒有我能撬開的鎖。', 'Aquí no hay nada que pueda forzar.', 'Aquí no hay nada que pueda forzar.', 'Здесь нечего вскрывать.'),
    (1973, 'lockpick_skill_too_low', 'My Lockpicking is %skill, %object needs %required.', 0, 0, '제 자물쇠 따기 숙련도는 %skill인데, %object에는 %required이(가) 필요합니다.', 'Ma compétence en Crochetage est de %skill, il faut %required pour %object.', 'Mein Schlossknacken ist %skill, für %object braucht es %required.', '我的开锁技能是%skill，%object需要%required。', '我的開鎖技能是%skill，%object需要%required。', 'Mi habilidad de Forzar cerraduras es %skill, %object necesita %required.', 'Mi habilidad de Forzar cerraduras es %skill, %object necesita %required.', 'Мой навык взлома замков: %skill, а для %object нужно %required.'),
    (1974, 'lockpick_failed', 'I could not pick the lock.', 0, 0, '자물쇠를 따지 못했습니다.', 'Je n''ai pas pu crocheter la serrure.', 'Ich konnte das Schloss nicht knacken.', '我没能撬开这把锁。', '我沒能撬開這把鎖。', 'No he podido forzar la cerradura.', 'No pude forzar la cerradura.', 'Мне не удалось вскрыть замок.');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('lockpick_nothing_to_pick', 100),
    ('lockpick_skill_too_low', 100),
    ('lockpick_failed', 100);
