DELETE FROM ai_playerbot_texts WHERE name IN (
    'eoe_speed_kill_missing',
    'eoe_speed_kill_fallback',
    'eoe_speed_kill_ready',
    'eoe_speed_kill_need_knight',
    'eoe_speed_kill_need_warlock',
    'eoe_speed_kill_need_warlocks',
    'eoe_speed_kill_need_banish',
    'eoe_prepull_use_iris'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'eoe_speed_kill_missing',
    'eoe_speed_kill_fallback',
    'eoe_speed_kill_ready',
    'eoe_speed_kill_need_knight',
    'eoe_speed_kill_need_warlock',
    'eoe_speed_kill_need_warlocks',
    'eoe_speed_kill_need_banish',
    'eoe_prepull_use_iris'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (2000, 'eoe_speed_kill_missing', 'Malygos speed kill is on, but we can''t do it and will play the normal Phase 1. Missing: %missing.', 0, 0, '말리고스 속공이 켜져 있지만 할 수 없어서 일반 1단계로 진행합니다. 부족한 것: %missing.', 'Le mode rapide de Malygos est activé, mais on ne peut pas le faire : on joue la phase 1 normale. Il manque : %missing.', 'Der Malygos-Speedkill ist an, aber wir können ihn nicht spielen und machen die normale Phase 1. Es fehlt: %missing.', '玛里苟斯速杀已开启，但我们做不到，将按普通第一阶段打。缺少：%missing。', '瑪里苟斯速殺已開啟，但我們做不到，將按普通第一階段打。缺少：%missing。', 'La muerte rápida de Malygos está activada, pero no podemos hacerla y jugaremos la fase 1 normal. Falta: %missing.', 'La muerte rápida de Malygos está activada, pero no podemos hacerla y jugaremos la fase 1 normal. Falta: %missing.', 'Быстрое убийство Малигоса включено, но мы не можем его сделать и играем обычную первую фазу. Не хватает: %missing.'),
    (2001, 'eoe_speed_kill_fallback', 'Malygos speed kill is off for this pull, we play the normal Phase 1. Missing: %missing.', 0, 0, '이번 전투에서는 말리고스 속공을 하지 않고 일반 1단계로 진행합니다. 부족한 것: %missing.', 'Pas de mode rapide de Malygos sur ce pull, on joue la phase 1 normale. Il manque : %missing.', 'Kein Malygos-Speedkill in diesem Versuch, wir spielen die normale Phase 1. Es fehlt: %missing.', '这次不打玛里苟斯速杀，按普通第一阶段打。缺少：%missing。', '這次不打瑪里苟斯速殺，按普通第一階段打。缺少：%missing。', 'En este intento no hay muerte rápida de Malygos, jugamos la fase 1 normal. Falta: %missing.', 'En este intento no hay muerte rápida de Malygos, jugamos la fase 1 normal. Falta: %missing.', 'В этой попытке быстрого убийства Малигоса не будет, играем обычную первую фазу. Не хватает: %missing.'),
    (2002, 'eoe_speed_kill_ready', 'Malygos speed kill: we have everyone we need now, so we''ll do it.', 0, 0, '말리고스 속공: 이제 필요한 인원이 모두 있으니 진행합니다.', 'Mode rapide de Malygos : on a maintenant tout le monde, on le fait.', 'Malygos-Speedkill: Jetzt sind alle da, die wir brauchen, wir machen ihn.', '玛里苟斯速杀：现在人齐了，我们按速杀打。', '瑪里苟斯速殺：現在人齊了，我們按速殺打。', 'Muerte rápida de Malygos: ya tenemos a todos los necesarios, la hacemos.', 'Muerte rápida de Malygos: ya tenemos a todos los necesarios, la hacemos.', 'Быстрое убийство Малигоса: теперь все нужные на месте, делаем.'),
    (2003, 'eoe_speed_kill_need_knight', 'a living Death Knight bot that isn''t the main tank', 0, 0, '메인 탱커가 아닌 살아 있는 죽음의 기사 봇', 'un bot chevalier de la mort en vie qui n''est pas le tank principal', 'ein lebender Todesritter-Bot, der nicht der Haupttank ist', '一个活着且不是主坦的死亡骑士机器人', '一個活著且不是主坦的死亡騎士機器人', 'un bot caballero de la Muerte vivo que no sea el tanque principal', 'un bot caballero de la Muerte vivo que no sea el tanque principal', 'живой бот-рыцарь смерти, который не главный танк'),
    (2004, 'eoe_speed_kill_need_warlock', 'one more living Warlock bot', 0, 0, '살아 있는 흑마법사 봇 1명 더', 'un bot démoniste en vie de plus', 'noch ein lebender Hexenmeister-Bot', '再来一个活着的术士机器人', '再來一個活著的術士機器人', 'un bot brujo vivo más', 'un bot brujo vivo más', 'ещё один живой бот-чернокнижник'),
    (2005, 'eoe_speed_kill_need_warlocks', 'two living Warlock bots', 0, 0, '살아 있는 흑마법사 봇 2명', 'deux bots démonistes en vie', 'zwei lebende Hexenmeister-Bots', '两个活着的术士机器人', '兩個活著的術士機器人', 'dos bots brujos vivos', 'dos bots brujos vivos', 'два живых бота-чернокнижника'),
    (2006, 'eoe_speed_kill_need_banish', 'a server where Banish works on Power Sparks', 0, 0, '마력의 불꽃에 추방이 통하는 서버', 'un serveur où Bannir marche sur les étincelles de puissance', 'ein Server, auf dem Verbannen bei Energiefunken wirkt', '放逐术对能量火花有效的服务器', '放逐術對力量火花有效的伺服器', 'un servidor donde Desterrar funcione con los Chispazos', 'un servidor donde Desterrar funcione con los Chispazos', 'сервер, где Изгнание действует на искры мощи'),
    (2007, 'eoe_prepull_use_iris', 'Malygos needs no countdown. Use the Focusing Iris, the bots get ready while he flies in', 0, 0, '말리고스는 초읽기가 필요 없습니다. 집중의 눈동자를 사용하면 그가 날아오는 동안 봇들이 준비합니다', 'Pas de compte à rebours pour Malygos. Utilisez l''iris de focalisation, les bots se préparent pendant qu''il arrive', 'Malygos braucht keinen Countdown. Benutzt die fokussierende Iris, die Bots machen sich bereit, während er heranfliegt', '玛里苟斯不需要倒计时。使用聚焦之虹，机器人会在他飞过来时做好准备', '瑪里苟斯不需要倒數。使用聚源虹膜，機器人會在他飛過來時做好準備', 'Malygos no necesita cuenta atrás. Usad el iris de enfoque, los bots se preparan mientras llega volando', 'Malygos no necesita cuenta atrás. Usen el iris de enfoque, los bots se preparan mientras llega volando', 'Для Малигоса отсчёт не нужен. Используйте Радужное Средоточие, боты подготовятся, пока он летит');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('eoe_speed_kill_missing', 100),
    ('eoe_speed_kill_fallback', 100),
    ('eoe_speed_kill_ready', 100),
    ('eoe_speed_kill_need_knight', 100),
    ('eoe_speed_kill_need_warlock', 100),
    ('eoe_speed_kill_need_warlocks', 100),
    ('eoe_speed_kill_need_banish', 100),
    ('eoe_prepull_use_iris', 100);
