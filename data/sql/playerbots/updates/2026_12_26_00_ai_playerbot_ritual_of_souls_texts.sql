DELETE FROM ai_playerbot_texts WHERE name IN (
    'ritual_of_souls_unknown',
    'ritual_of_souls_combat',
    'ritual_of_souls_cooldown',
    'ritual_of_souls_no_shard',
    'ritual_of_souls_cannot_cast'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'ritual_of_souls_unknown',
    'ritual_of_souls_combat',
    'ritual_of_souls_cooldown',
    'ritual_of_souls_no_shard',
    'ritual_of_souls_cannot_cast'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1975, 'ritual_of_souls_unknown', 'I don''t know %spell', 0, 0, '%spell 주문을 모릅니다', 'Je ne connais pas %spell', 'Ich kenne %spell nicht', '我不会%spell', '我不會%spell', 'No conozco %spell', 'No conozco %spell', 'Я не знаю заклинание %spell'),
    (1976, 'ritual_of_souls_combat', 'I can''t cast %spell in combat', 0, 0, '전투 중에는 %spell 주문을 시전할 수 없습니다', 'Je ne peux pas lancer %spell en combat', 'Ich kann %spell nicht im Kampf wirken', '战斗中无法施放%spell', '戰鬥中無法施放%spell', 'No puedo lanzar %spell en combate', 'No puedo lanzar %spell en combate', 'Я не могу применить %spell в бою'),
    (1977, 'ritual_of_souls_cooldown', '%spell is on cooldown', 0, 0, '%spell 주문이 재사용 대기 중입니다', '%spell est en temps de recharge', '%spell hat noch Abklingzeit', '%spell正在冷却', '%spell正在冷卻', '%spell aún está en tiempo de reutilización', '%spell todavía está en tiempo de reutilización', '%spell еще восстанавливается'),
    (1978, 'ritual_of_souls_no_shard', 'I need a %item to cast %spell', 0, 0, '%spell 주문을 시전하려면 %item 아이템이 필요합니다', 'Il me faut %item pour lancer %spell', 'Ich brauche %item, um %spell zu wirken', '施放%spell需要%item', '施放%spell需要%item', 'Necesito %item para lanzar %spell', 'Necesito %item para lanzar %spell', 'Чтобы применить %spell, мне нужен предмет %item'),
    (1979, 'ritual_of_souls_cannot_cast', 'I can''t cast %spell right now', 0, 0, '지금은 %spell 주문을 시전할 수 없습니다', 'Je ne peux pas lancer %spell pour le moment', 'Ich kann %spell gerade nicht wirken', '我现在无法施放%spell', '我現在無法施放%spell', 'No puedo lanzar %spell ahora mismo', 'No puedo lanzar %spell en este momento', 'Сейчас я не могу применить %spell');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('ritual_of_souls_unknown', 100),
    ('ritual_of_souls_combat', 100),
    ('ritual_of_souls_cooldown', 100),
    ('ritual_of_souls_no_shard', 100),
    ('ritual_of_souls_cannot_cast', 100);
