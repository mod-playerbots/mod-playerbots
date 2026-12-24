DELETE FROM ai_playerbot_texts WHERE name IN ('toc_death_grip_skip', 'toc_anubarak_burrower_hold', 'toc_compass_north', 'toc_compass_northwest', 'toc_compass_west', 'toc_compass_southwest', 'toc_compass_south', 'toc_compass_southeast', 'toc_compass_east', 'toc_compass_northeast');

DELETE FROM ai_playerbot_texts_chance WHERE name IN ('toc_death_grip_skip', 'toc_anubarak_burrower_hold', 'toc_compass_north', 'toc_compass_northwest', 'toc_compass_west', 'toc_compass_southwest', 'toc_compass_south', 'toc_compass_southeast', 'toc_compass_east', 'toc_compass_northeast');

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1948, 'toc_death_grip_skip', 'Death Grip ready in %seconds s, skipping my grip', 0, 0, '죽음의 손아귀 %seconds초 후 사용 가능, 이번 당기기는 건너뜁니다', 'Poigne de la mort prête dans %seconds s, je passe mon tour', 'Todesgriff bereit in %seconds s, ich setze meinen Griff aus', '死亡之握%seconds秒后就绪，跳过我的拉人', '死亡之握%seconds秒後就緒，跳過我的拉人', 'Atracción letal lista en %seconds s, me salto mi turno', 'Atracción letal lista en %seconds s, me salto mi turno', 'Хватка смерти будет готова через %seconds с, пропускаю свою очередь'),
    (1949, 'toc_anubarak_burrower_hold', '%name: hold your burrowers %yards yards %direction of your frost patch (pinged), off every patch', 0, 0, '%name: 굴착자들을 서리 장판에서 %direction으로 %yards미터 지점에 잡아 두세요 (핑 표시), 어떤 장판에도 들어가지 마세요', '%name : garde tes fouisseurs à %yards mètres %direction ta zone de givre (signalée), hors de toute zone', '%name: halte deine Buddler %yards Meter %direction deiner Frostzone (gepingt), außerhalb jeder Zone', '%name：把你的钻地者拉到你的冰霜区域%direction%yards码处（已标记），避开所有冰霜区域', '%name：把你的鑽地者拉到你的冰霜區域%direction%yards碼處（已標記），避開所有冰霜區域', '%name: mantén a tus excavadores a %yards metros %direction tu zona de escarcha (marcada), fuera de toda zona', '%name: mantén a tus excavadores a %yards metros %direction tu zona de escarcha (marcada), fuera de toda zona', '%name: держи своих землекопов в %yards м %direction своей ледяной зоны (отмечено), вне всех зон'),
    (1950, 'toc_compass_north', 'north', 0, 0, '북쪽', 'au nord de', 'nördlich', '北边', '北邊', 'al norte de', 'al norte de', 'к северу от'),
    (1951, 'toc_compass_northwest', 'northwest', 0, 0, '북서쪽', 'au nord-ouest de', 'nordwestlich', '西北边', '西北邊', 'al noroeste de', 'al noroeste de', 'к северо-западу от'),
    (1952, 'toc_compass_west', 'west', 0, 0, '서쪽', 'à l''ouest de', 'westlich', '西边', '西邊', 'al oeste de', 'al oeste de', 'к западу от'),
    (1953, 'toc_compass_southwest', 'southwest', 0, 0, '남서쪽', 'au sud-ouest de', 'südwestlich', '西南边', '西南邊', 'al suroeste de', 'al suroeste de', 'к юго-западу от'),
    (1954, 'toc_compass_south', 'south', 0, 0, '남쪽', 'au sud de', 'südlich', '南边', '南邊', 'al sur de', 'al sur de', 'к югу от'),
    (1955, 'toc_compass_southeast', 'southeast', 0, 0, '남동쪽', 'au sud-est de', 'südöstlich', '东南边', '東南邊', 'al sureste de', 'al sureste de', 'к юго-востоку от'),
    (1956, 'toc_compass_east', 'east', 0, 0, '동쪽', 'à l''est de', 'östlich', '东边', '東邊', 'al este de', 'al este de', 'к востоку от'),
    (1957, 'toc_compass_northeast', 'northeast', 0, 0, '북동쪽', 'au nord-est de', 'nordöstlich', '东北边', '東北邊', 'al noreste de', 'al noreste de', 'к северо-востоку от');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('toc_death_grip_skip', 100),
    ('toc_anubarak_burrower_hold', 100),
    ('toc_compass_north', 100),
    ('toc_compass_northwest', 100),
    ('toc_compass_west', 100),
    ('toc_compass_southwest', 100),
    ('toc_compass_south', 100),
    ('toc_compass_southeast', 100),
    ('toc_compass_east', 100),
    ('toc_compass_northeast', 100);
