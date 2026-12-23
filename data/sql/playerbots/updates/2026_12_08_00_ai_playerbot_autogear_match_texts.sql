-- #########################################################
-- Playerbots - Add bis refusal text for AutoGearMatchOnly /
-- AutoGearMatchQuality
-- Localized for all WotLK locales (koKR, frFR, deDE, zhCN,
-- zhTW, esES, esMX, ruRU)
-- #########################################################

DELETE FROM ai_playerbot_texts
WHERE name = 'bis_match_only_refused_error';

DELETE FROM ai_playerbot_texts_chance
WHERE name = 'bis_match_only_refused_error';

INSERT INTO `ai_playerbot_texts`
(`id`, `name`, `text`, `say_type`, `reply_type`,
 `text_loc1`, `text_loc2`, `text_loc3`, `text_loc4`,
 `text_loc5`, `text_loc6`, `text_loc7`, `text_loc8`)
VALUES (
1964,
'bis_match_only_refused_error',
'bis is not allowed, I can only match your gear. Use autogear instead.',
0, 0,
'bis는 허용되지 않습니다. 당신의 장비에만 맞출 수 있습니다. 대신 autogear를 사용하세요.',
'bis n''est pas autorisé, je ne peux qu''égaler votre équipement. Utilisez autogear à la place.',
'bis ist nicht erlaubt, ich kann mich nur an deine Ausrüstung anpassen. Verwende stattdessen autogear.',
'bis不可用，我只能匹配你的装备。请改用autogear。',
'bis不可用，我只能配合你的裝備。請改用autogear。',
'bis no está permitido, solo puedo igualar tu equipo. Usa autogear en su lugar.',
'bis no está permitido, solo puedo igualar tu equipo. Usa autogear en su lugar.',
'bis не разрешён, я могу только подобрать экипировку под вашу. Используйте autogear.'
);

INSERT INTO ai_playerbot_texts_chance (name, probability)
VALUES ('bis_match_only_refused_error', 100);
