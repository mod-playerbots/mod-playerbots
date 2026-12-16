DELETE FROM ai_playerbot_texts WHERE name IN (
    'bwl_wyrmguard_pull_wait_error',
    'bwl_wyrmguard_pull_stance_error'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'bwl_wyrmguard_pull_wait_error',
    'bwl_wyrmguard_pull_stance_error'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1963, 'bwl_wyrmguard_pull_wait_error', 'Pull cancelled: a drake is too close to the pack.', 0, 0, '풀링 취소: 용이 무리에 너무 가깝습니다.', 'Pull annulé : un drake est trop près du groupe.', 'Pull abgebrochen: Ein Drache ist zu nah an der Gruppe.', '拉怪取消：有龙太靠近怪群。', '拉怪取消：有龍太靠近怪群。', 'Pull cancelado: un dragón está demasiado cerca del grupo.', 'Pull cancelado: un dragón está demasiado cerca del grupo.', 'Пулл отменен: дракон слишком близко к группе.');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1964, 'bwl_wyrmguard_pull_stance_error', 'Pull cancelled: I need Defensive Stance first.', 0, 0, '풀링 취소: 먼저 방어 태세가 필요합니다.', 'Pull annulé : j''ai d''abord besoin de la Position défensive.', 'Pull abgebrochen: Ich brauche zuerst die Verteidigungshaltung.', '拉怪取消：我需要先进入防御姿态。', '拉怪取消：我需要先進入防禦姿態。', 'Pull cancelado: primero necesito la Actitud defensiva.', 'Pull cancelado: primero necesito la Actitud defensiva.', 'Пулл отменен: сначала мне нужна оборонительная стойка.');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('bwl_wyrmguard_pull_wait_error', 100),
    ('bwl_wyrmguard_pull_stance_error', 100);
