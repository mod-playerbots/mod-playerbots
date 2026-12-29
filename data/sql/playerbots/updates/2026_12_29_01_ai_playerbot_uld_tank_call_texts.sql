DELETE FROM ai_playerbot_texts WHERE name IN (
    'uld_tank_call_low',
    'uld_tank_call_big_bang',
    'uld_tank_call_raid_hits',
    'uld_tank_call_thorim_stacks',
    'uld_tank_call_guardian_nova',
    'uld_tank_call_yogg_low',
    'uld_tank_call_beacon_heal',
    'uld_tank_call_guardian_pile'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'uld_tank_call_low',
    'uld_tank_call_big_bang',
    'uld_tank_call_raid_hits',
    'uld_tank_call_thorim_stacks',
    'uld_tank_call_guardian_nova',
    'uld_tank_call_yogg_low',
    'uld_tank_call_beacon_heal',
    'uld_tank_call_guardian_pile'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1991, 'uld_tank_call_low', 'you are low', 0, 0, '생명력이 낮습니다', 'tu as peu de vie', 'du hast wenig Leben', '你血量低', '你血量低', 'tienes poca vida', 'tienes poca vida', 'у тебя мало здоровья'),
    (1992, 'uld_tank_call_big_bang', 'Big Bang hits you', 0, 0, '대폭발을 맞습니다', 'Big Bang va te toucher', 'Großer Knall trifft dich', '大爆炸要打到你了', '大爆炸要打到你了', 'el Big Bang te va a golpear', 'el Big Bang te va a golpear', 'Большой взрыв ударит по тебе'),
    (1993, 'uld_tank_call_raid_hits', 'stars or meteors are hitting the raid', 0, 0, '별이나 유성이 공격대를 때리고 있습니다', 'des étoiles ou des météores touchent le raid', 'Sterne oder Meteore treffen den Schlachtzug', '星星或流星正在打团队', '星星或流星正在打團隊', 'estrellas o meteoros están golpeando a la banda', 'estrellas o meteoros están golpeando a la banda', 'звезды или метеоры бьют по рейду'),
    (1994, 'uld_tank_call_thorim_stacks', 'Thorim hits hard (%count stacks)', 0, 0, '토림의 공격이 강합니다 (%count중첩)', 'Thorim frappe fort (%count charges)', 'Thorim schlägt hart zu (%count Stapel)', '托里姆伤害很高（%count层）', '索林姆傷害很高（%count層）', 'Thorim pega fuerte (%count acumulaciones)', 'Thorim pega fuerte (%count acumulaciones)', 'Торим бьет сильно (зарядов: %count)'),
    (1995, 'uld_tank_call_guardian_nova', 'a Guardian next to you is about to explode', 0, 0, '옆에 있는 수호자가 곧 폭발합니다', 'un gardien à côté de toi va exploser', 'ein Wächter neben dir explodiert gleich', '你旁边的守护者快要爆炸了', '你旁邊的守護者快要爆炸了', 'un guardián a tu lado está a punto de explotar', 'un guardián a tu lado está a punto de explotar', 'страж рядом с тобой сейчас взорвется'),
    (1996, 'uld_tank_call_yogg_low', 'Yogg is low and strong Guardians are on you', 0, 0, '요그사론의 생명력이 낮고 강한 수호자들이 당신을 공격합니다', 'Yogg a peu de vie et des gardiens puissants sont sur toi', 'Yogg hat wenig Leben und starke Wächter greifen dich an', '尤格血量低，强力守护者正在打你', '尤格血量低，強力守護者正在打你', 'Yogg tiene poca vida y te atacan guardianes fuertes', 'Yogg tiene poca vida y te atacan guardianes fuertes', 'у Йогга мало здоровья, а на тебе сильные стражи'),
    (1997, 'uld_tank_call_beacon_heal', 'the beacon healed %count Guardians on you', 0, 0, '봉화가 당신을 공격하는 수호자 %count명을 치유했습니다', 'la balise a soigné %count gardiens sur toi', 'das Leuchtfeuer hat %count Wächter an dir geheilt', '信标治疗了打你的%count个守护者', '信標治療了打你的%count個守護者', 'la baliza ha sanado a %count guardianes que te atacan', 'la baliza sanó a %count guardianes que te atacan', 'маяк исцелил стражей на тебе: %count'),
    (1998, 'uld_tank_call_guardian_pile', '%count Guardians on you and you are low', 0, 0, '수호자 %count명이 당신을 공격 중이고 생명력이 낮습니다', '%count gardiens sur toi et tu as peu de vie', '%count Wächter an dir und du hast wenig Leben', '%count个守护者在打你，你血量低', '%count個守護者在打你，你血量低', '%count guardianes te atacan y tienes poca vida', '%count guardianes te atacan y tienes poca vida', 'на тебе стражей: %count, и у тебя мало здоровья');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('uld_tank_call_low', 100),
    ('uld_tank_call_big_bang', 100),
    ('uld_tank_call_raid_hits', 100),
    ('uld_tank_call_thorim_stacks', 100),
    ('uld_tank_call_guardian_nova', 100),
    ('uld_tank_call_yogg_low', 100),
    ('uld_tank_call_beacon_heal', 100),
    ('uld_tank_call_guardian_pile', 100);
