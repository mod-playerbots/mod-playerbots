DELETE FROM ai_playerbot_texts WHERE name IN (
    'raid_human_tank_call'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'raid_human_tank_call'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1980, 'raid_human_tank_call', '%spell now: %why', 0, 0, '지금 %spell 사용: %why', '%spell maintenant : %why', '%spell jetzt: %why', '现在使用%spell：%why', '現在使用%spell：%why', '%spell ahora: %why', '%spell ahora: %why', 'Сейчас %spell: %why');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('raid_human_tank_call', 100);
