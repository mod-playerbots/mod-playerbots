DELETE FROM ai_playerbot_texts WHERE name IN (
    'kalecgos_tank_sent_to_spectral_realm',
    'kalecgos_tank_should_enter_spectral_realm',
    'kalecgos_health_call_first_under',
    'kalecgos_health_call_hold',
    'kalecgos_health_call_together',
    'kalecgos_health_call_release',
    'kalecgos_end_hold',
    'kalecgos_sathrovarr_banished',
    'kalecgos_name_kalecgos',
    'kalecgos_name_sathrovarr',
    'kiljaeden_designated_dragon_orb_user',
    'kiljaeden_no_designated_dragon_orb_user',
    'kiljaeden_dragon_orb_user_handover',
    'class_role_alythess_paladin_tank',
    'class_role_class_protection_paladin'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'kalecgos_tank_sent_to_spectral_realm',
    'kalecgos_tank_should_enter_spectral_realm',
    'kalecgos_health_call_first_under',
    'kalecgos_health_call_hold',
    'kalecgos_health_call_together',
    'kalecgos_health_call_release',
    'kalecgos_end_hold',
    'kalecgos_sathrovarr_banished',
    'kalecgos_name_kalecgos',
    'kalecgos_name_sathrovarr',
    'kiljaeden_designated_dragon_orb_user',
    'kiljaeden_no_designated_dragon_orb_user',
    'kiljaeden_dragon_orb_user_handover',
    'class_role_alythess_paladin_tank',
    'class_role_class_protection_paladin'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1948, 'kalecgos_tank_sent_to_spectral_realm', 'Tank %tank has been sent to the Spectral Realm. The active Kalecgos tank is %current.', 0, 0, '탱커 %tank 님이 영혼의 영역으로 보내졌습니다. 현재 칼렉고스 탱커는 %current 님입니다.', 'Le tank %tank a été envoyé dans le Royaume spectral. Le tank actif de Kalecgos est %current.', 'Tank %tank wurde ins Spektralreich geschickt. Der aktive Kalecgos-Tank ist %current.', '坦克%tank已被送入灵魂国度。当前卡雷苟斯的坦克是%current。', '坦克%tank已被送入靈魂國度。目前卡雷苟斯的坦克是%current。', 'El tanque %tank ha sido enviado al Reino Espectral. El tanque activo de Kalecgos es %current.', 'El tanque %tank fue enviado al Reino Espectral. El tanque activo de Kalecgos es %current.', 'Танк %tank отправлен в Призрачный мир. Сейчас Калесгоса танкует %current.');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1949, 'kalecgos_tank_should_enter_spectral_realm', 'Tank %tank should enter the Spectral Realm. The active Kalecgos tank is %current.', 0, 0, '탱커 %tank 님은 영혼의 영역으로 들어가야 합니다. 현재 칼렉고스 탱커는 %current 님입니다.', 'Le tank %tank doit entrer dans le Royaume spectral. Le tank actif de Kalecgos est %current.', 'Tank %tank sollte das Spektralreich betreten. Der aktive Kalecgos-Tank ist %current.', '坦克%tank应进入灵魂国度。当前卡雷苟斯的坦克是%current。', '坦克%tank應進入靈魂國度。目前卡雷苟斯的坦克是%current。', 'El tanque %tank debe entrar en el Reino Espectral. El tanque activo de Kalecgos es %current.', 'El tanque %tank debe entrar al Reino Espectral. El tanque activo de Kalecgos es %current.', 'Танк %tank должен войти в Призрачный мир. Сейчас Калесгоса танкует %current.');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1950, 'kalecgos_health_call_first_under', '%boss is at 15% health!', 0, 0, '%boss의 생명력이 15%입니다!', '%boss est à 15% de vie !', '%boss hat noch 15% Gesundheit!', '%boss的生命值为15%！', '%boss的生命值為15%！', '¡%boss está al 15% de salud!', '¡%boss está al 15% de salud!', '%boss: 15% здоровья!');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1951, 'kalecgos_health_call_hold', '%boss is at %health%. Stop attacking %low until %boss reaches 15%!', 0, 0, '%boss의 생명력은 %health%입니다. %boss의 생명력이 15%가 될 때까지 %low 공격을 멈추세요!', '%boss est à %health%. Arrêtez d''attaquer %low jusqu''à ce que %boss atteigne 15% !', '%boss ist bei %health%. Greift %low nicht an, bis %boss 15% erreicht!', '%boss的生命值为%health%。停止攻击%low，直到%boss降到15%！', '%boss的生命值為%health%。停止攻擊%low，直到%boss降到15%！', '%boss está al %health%. ¡Dejad de atacar a %low hasta que %boss llegue al 15%!', '%boss está al %health%. ¡Dejen de atacar a %low hasta que %boss llegue al 15%!', '%boss: %health% здоровья. Не атакуйте босса %low, пока %boss не опустится до 15%!');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1952, 'kalecgos_health_call_together', '%boss is at %health%. Keep attacking both together!', 0, 0, '%boss의 생명력은 %health%입니다. 계속 둘 다 함께 공격하세요!', '%boss est à %health%. Continuez d''attaquer les deux en même temps !', '%boss ist bei %health%. Greift weiter beide gleichzeitig an!', '%boss的生命值为%health%。继续同时攻击两个首领！', '%boss的生命值為%health%。繼續同時攻擊兩個首領！', '%boss está al %health%. ¡Seguid atacando a los dos a la vez!', '%boss está al %health%. ¡Sigan atacando a los dos a la vez!', '%boss: %health% здоровья. Продолжайте атаковать обоих одновременно!');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1953, 'kalecgos_health_call_release', '%boss has reached 15%. Attack %low again!', 0, 0, '%boss의 생명력이 15%에 도달했습니다. 다시 %low을(를) 공격하세요!', '%boss a atteint 15%. Attaquez de nouveau %low !', '%boss hat 15% erreicht. Greift %low wieder an!', '%boss已降到15%。重新攻击%low！', '%boss已降到15%。重新攻擊%low！', '%boss ha llegado al 15%. ¡Volved a atacar a %low!', '%boss llegó al 15%. ¡Vuelvan a atacar a %low!', '%boss опустился до 15%. Снова атакуйте босса %low!');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1954, 'kalecgos_end_hold', 'Kalecgos is at 5%. Stop attacking him until Sathrovarr is banished!', 0, 0, '칼렉고스의 생명력이 5%입니다. 사스로바르가 추방될 때까지 칼렉고스 공격을 멈추세요!', 'Kalecgos est à 5%. Arrêtez de l''attaquer jusqu''à ce que Sathrovarr soit banni !', 'Kalecgos ist bei 5%. Greift ihn nicht an, bis Sathrovarr verbannt ist!', '卡雷苟斯的生命值为5%。在萨索瓦尔被放逐之前停止攻击他！', '卡雷苟斯的生命值為5%。在薩索瓦爾被放逐之前停止攻擊他！', 'Kalecgos está al 5%. ¡Dejad de atacarlo hasta que Sathrovarr sea desterrado!', 'Kalecgos está al 5%. ¡Dejen de atacarlo hasta que Sathrovarr sea desterrado!', 'У Калесгоса 5% здоровья. Не атакуйте его, пока Сатроварр не будет изгнан!');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1955, 'kalecgos_sathrovarr_banished', 'Sathrovarr is banished. Finish Kalecgos!', 0, 0, '사스로바르가 추방되었습니다. 칼렉고스를 마무리하세요!', 'Sathrovarr est banni. Achevez Kalecgos !', 'Sathrovarr ist verbannt. Erledigt Kalecgos!', '萨索瓦尔已被放逐。解决卡雷苟斯！', '薩索瓦爾已被放逐。解決卡雷苟斯！', 'Sathrovarr ha sido desterrado. ¡Acabad con Kalecgos!', 'Sathrovarr fue desterrado. ¡Acaben con Kalecgos!', 'Сатроварр изгнан. Добивайте Калесгоса!');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1956, 'kiljaeden_designated_dragon_orb_user', '%bot is the first assistant bot and the designated dragon orb user. If you would like only players to control dragons, please remove assistant flags from all bots.', 0, 0, '%bot 님이 첫 번째 부공격대장 봇이며 푸른용군단의 수정구 사용자로 지정되었습니다. 플레이어만 용을 조종하게 하려면 모든 봇의 부공격대장 권한을 해제하세요.', '%bot est le premier bot avec le statut d''assistant et utilisera les orbes du vol bleu. Si vous voulez que seuls des joueurs contrôlent les dragons, retirez le statut d''assistant de tous les bots.', '%bot ist der erste Bot mit Assistentenstatus und benutzt die Kugeln des blauen Drachenschwarms. Wenn nur Spieler die Drachen steuern sollen, entziehe allen Bots den Assistentenstatus.', '%bot是第一个拥有团队助理权限的机器人，被指定使用蓝龙宝珠。如果只想让玩家控制巨龙，请取消所有机器人的团队助理权限。', '%bot是第一個具有團隊助理權限的機器人，被指定使用藍龍軍團寶珠。如果只想讓玩家控制巨龍，請取消所有機器人的團隊助理權限。', '%bot es el primer bot con permiso de ayudante y usará los Orbes del Vuelo Azul. Si quieres que solo los jugadores controlen a los dragones, quita el permiso de ayudante a todos los bots.', '%bot es el primer bot con permiso de asistente y usará los Orbes del Vuelo Azul. Si quieres que solo los jugadores controlen a los dragones, quítale el permiso de asistente a todos los bots.', '%bot является первым ботом с правами помощника и будет использовать Шары Синих Драконов. Если драконами должны управлять только игроки, снимите права помощника со всех ботов.');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1957, 'kiljaeden_no_designated_dragon_orb_user', 'No bot has an assistant flag, and therefore a player must control the dragons. If you would like a bot to control the dragons, please set the assistant flag for a bot.', 0, 0, '부공격대장 권한이 있는 봇이 없으므로 플레이어가 용을 조종해야 합니다. 봇이 용을 조종하게 하려면 봇 하나에게 부공격대장 권한을 주세요.', 'Aucun bot n''a le statut d''assistant, un joueur doit donc contrôler les dragons. Si vous voulez qu''un bot contrôle les dragons, donnez le statut d''assistant à un bot.', 'Kein Bot hat Assistentenstatus, daher muss ein Spieler die Drachen steuern. Wenn ein Bot die Drachen steuern soll, gib einem Bot den Assistentenstatus.', '没有机器人拥有团队助理权限，因此必须由玩家控制巨龙。如果想让机器人控制巨龙，请给一个机器人团队助理权限。', '沒有機器人具有團隊助理權限，因此必須由玩家控制巨龍。如果想讓機器人控制巨龍，請給一個機器人團隊助理權限。', 'Ningún bot tiene permiso de ayudante, así que un jugador debe controlar a los dragones. Si quieres que un bot controle a los dragones, da permiso de ayudante a un bot.', 'Ningún bot tiene permiso de asistente, así que un jugador debe controlar a los dragones. Si quieres que un bot controle a los dragones, dale permiso de asistente a un bot.', 'Ни у одного бота нет прав помощника, поэтому драконами должен управлять игрок. Если драконами должен управлять бот, дайте одному боту права помощника.');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1958, 'kiljaeden_dragon_orb_user_handover', '%bot takes over as the dragon orb user.', 0, 0, '%bot 님이 푸른용군단의 수정구 사용자를 이어받습니다.', '%bot prend le relais et utilisera les orbes du vol bleu.', '%bot übernimmt die Kugeln des blauen Drachenschwarms.', '%bot接替成为蓝龙宝珠使用者。', '%bot接替成為藍龍軍團寶珠使用者。', '%bot toma el relevo y usará los Orbes del Vuelo Azul.', '%bot toma el relevo y usará los Orbes del Vuelo Azul.', '%bot теперь использует Шары Синих Драконов.');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1959, 'class_role_alythess_paladin_tank', 'Alythess paladin tank', 0, 0, '알리테스 성기사 탱커', 'tank paladin d''Alythess', 'Alythess-Paladintank', '奥蕾塞丝圣骑士坦克', '艾黎瑟絲聖騎士坦克', 'tanque paladín de Alythess', 'tanque paladín de Alythess', 'Танк-паладин для Алитессы');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1960, 'class_role_class_protection_paladin', 'Protection Paladin', 0, 0, '보호 성기사', 'Paladin Protection', 'Schutzpaladin', '防护圣骑士', '防護聖騎士', 'Paladín Protección', 'Paladín Protección', 'Паладин (Защита)');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1961, 'kalecgos_name_kalecgos', 'Kalecgos', 0, 0, '칼렉고스', 'Kalecgos', 'Kalecgos', '卡雷苟斯', '卡雷苟斯', 'Kalecgos', 'Kalecgos', 'Калесгос');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1962, 'kalecgos_name_sathrovarr', 'Sathrovarr', 0, 0, '사스로바르', 'Sathrovarr', 'Sathrovarr', '萨索瓦尔', '薩索瓦爾', 'Sathrovarr', 'Sathrovarr', 'Сатроварр');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('kalecgos_tank_sent_to_spectral_realm', 100),
    ('kalecgos_tank_should_enter_spectral_realm', 100),
    ('kalecgos_health_call_first_under', 100),
    ('kalecgos_health_call_hold', 100),
    ('kalecgos_health_call_together', 100),
    ('kalecgos_health_call_release', 100),
    ('kalecgos_end_hold', 100),
    ('kalecgos_sathrovarr_banished', 100),
    ('kalecgos_name_kalecgos', 100),
    ('kalecgos_name_sathrovarr', 100),
    ('kiljaeden_designated_dragon_orb_user', 100),
    ('kiljaeden_no_designated_dragon_orb_user', 100),
    ('kiljaeden_dragon_orb_user_handover', 100),
    ('class_role_alythess_paladin_tank', 100),
    ('class_role_class_protection_paladin', 100);
