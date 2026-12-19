DELETE FROM ai_playerbot_texts WHERE name IN (
    'bwl_wyrmguard_ebonroc_wait',
    'bwl_wyrmguard_tanks_position',
    'bwl_wyrmguard_ebonroc_clear',
    'bwl_wyrmguard_command_held'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'bwl_wyrmguard_ebonroc_wait',
    'bwl_wyrmguard_tanks_position',
    'bwl_wyrmguard_ebonroc_clear',
    'bwl_wyrmguard_command_held'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1968, 'bwl_wyrmguard_ebonroc_wait', 'Wait, Ebonroc is close to the pack.', 0, 0, '기다리세요, 에본로크가 무리 가까이에 있습니다.', 'Attendez, Rochébène est près du groupe.', 'Wartet, Schattenschwinge ist nah an der Gruppe.', '等等，埃博诺克离怪群太近了。', '等等，埃博諾克離怪群太近了。', 'Esperad, Ebanorroca está cerca del grupo.', 'Esperen, Ebanorroca está cerca del grupo.', 'Ждите, Черноскал рядом с группой.');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1969, 'bwl_wyrmguard_tanks_position', 'Wait, the tanks are getting into position.', 0, 0, '기다리세요, 탱커들이 자리를 잡고 있습니다.', 'Attendez, les tanks se mettent en place.', 'Wartet, die Tanks gehen in Position.', '等等，坦克正在就位。', '等等，坦克正在就位。', 'Esperad, los tanques se están colocando.', 'Esperen, los tanques se están colocando.', 'Ждите, танки занимают позиции.');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1970, 'bwl_wyrmguard_ebonroc_clear', 'Clear, Ebonroc is walking away. Pull them back to the tanks.', 0, 0, '이제 안전합니다, 에본로크가 멀어지고 있습니다. 탱커들에게 끌고 오세요.', 'C''est bon, Rochébène s''éloigne. Ramenez-les vers les tanks.', 'Frei, Schattenschwinge geht weg. Zieht sie zu den Tanks zurück.', '安全了，埃博诺克正在走开。把它们拉回坦克这边。', '安全了，埃博諾克正在走開。把牠們拉回坦克這邊。', 'Despejado, Ebanorroca se aleja. Traedlos hasta los tanques.', 'Despejado, Ebanorroca se aleja. Tráiganlos hasta los tanques.', 'Чисто, Черноскал уходит. Тащите их к танкам.');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1971, 'bwl_wyrmguard_command_held', 'Not yet, Ebonroc is close to the pack. Wait until he walks back up his ramp.', 0, 0, '아직 안 됩니다, 에본로크가 무리 가까이에 있습니다. 그가 경사로 위로 돌아갈 때까지 기다리세요.', 'Pas encore, Rochébène est près du groupe. Attendez qu''il remonte sa rampe.', 'Noch nicht, Schattenschwinge ist nah an der Gruppe. Wartet, bis er die Rampe wieder hinaufgeht.', '还不行，埃博诺克离怪群太近了。等他走回坡道上面。', '還不行，埃博諾克離怪群太近了。等他走回坡道上面。', 'Todavía no, Ebanorroca está cerca del grupo. Esperad a que vuelva a subir su rampa.', 'Todavía no, Ebanorroca está cerca del grupo. Esperen a que vuelva a subir su rampa.', 'Пока нет, Черноскал рядом с группой. Ждите, пока он не поднимется обратно по рампе.');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('bwl_wyrmguard_ebonroc_wait', 100),
    ('bwl_wyrmguard_tanks_position', 100),
    ('bwl_wyrmguard_ebonroc_clear', 100),
    ('bwl_wyrmguard_command_held', 100);
