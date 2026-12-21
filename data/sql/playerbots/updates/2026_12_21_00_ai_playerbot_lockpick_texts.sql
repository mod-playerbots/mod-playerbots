DELETE FROM ai_playerbot_texts WHERE name IN (
    'lockpick_nothing_to_pick',
    'lockpick_skill_too_low'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'lockpick_nothing_to_pick',
    'lockpick_skill_too_low'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1968, 'lockpick_nothing_to_pick', 'Nothing here I can pick.', 0, 0, '여기에는 제가 딸 수 있는 자물쇠가 없습니다.', 'Il n''y a rien ici que je puisse crocheter.', 'Hier gibt es nichts, was ich knacken kann.', '这里没有我能撬开的锁。', '這裡沒有我能撬開的鎖。', 'Aquí no hay nada que pueda forzar.', 'Aquí no hay nada que pueda forzar.', 'Здесь нечего вскрывать.'),
    (1969, 'lockpick_skill_too_low', 'My Lockpicking is %skill, this needs %required.', 0, 0, '제 자물쇠 따기 숙련도는 %skill인데, 여기에는 %required이(가) 필요합니다.', 'Ma compétence en Crochetage est de %skill, il faut %required.', 'Mein Schlossknacken ist %skill, hierfür braucht es %required.', '我的开锁技能是%skill，这个需要%required。', '我的開鎖技能是%skill，這個需要%required。', 'Mi habilidad de Forzar cerraduras es %skill, esto necesita %required.', 'Mi habilidad de Forzar cerraduras es %skill, esto necesita %required.', 'Мой навык взлома замков: %skill, а нужно %required.');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('lockpick_nothing_to_pick', 100),
    ('lockpick_skill_too_low', 100);
