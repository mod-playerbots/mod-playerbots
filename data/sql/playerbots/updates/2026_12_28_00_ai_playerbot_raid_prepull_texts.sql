DELETE FROM ai_playerbot_texts WHERE name IN (
    'raid_prepull_count',
    'raid_prepull_now',
    'raid_prepull_tank_dead',
    'raid_prepull_not_here',
    'raid_prepull_dead',
    'raid_prepull_not_in_place',
    'raid_prepull_health',
    'raid_prepull_mana',
    'raid_prepull_off',
    'raid_prepull_no_places',
    'raid_prepull_no_boss',
    'raid_prepull_script',
    'raid_prepull_not_ready',
    'raid_prepull_places_left',
    'raid_prepull_none',
    'raid_prepull_cancelled',
    'raid_prepull_usage'
);

DELETE FROM ai_playerbot_texts_chance WHERE name IN (
    'raid_prepull_count',
    'raid_prepull_now',
    'raid_prepull_tank_dead',
    'raid_prepull_not_here',
    'raid_prepull_dead',
    'raid_prepull_not_in_place',
    'raid_prepull_health',
    'raid_prepull_mana',
    'raid_prepull_off',
    'raid_prepull_no_places',
    'raid_prepull_no_boss',
    'raid_prepull_script',
    'raid_prepull_not_ready',
    'raid_prepull_places_left',
    'raid_prepull_none',
    'raid_prepull_cancelled',
    'raid_prepull_usage'
);

INSERT INTO ai_playerbot_texts
    (id, name, text, say_type, reply_type, text_loc1, text_loc2, text_loc3, text_loc4, text_loc5, text_loc6, text_loc7, text_loc8)
VALUES
    (1981, 'raid_prepull_now', 'Pull now', 0, 0, '지금 풀링', 'Pull maintenant', 'Jetzt pullen', '现在开怪', '現在開怪', 'Pull ahora', 'Pull ahora', 'Пулл'),
    (1982, 'raid_prepull_tank_dead', 'Pull cancelled, the tank is dead', 0, 0, '풀링 취소, 탱커가 죽었습니다', 'Pull annulé, le tank est mort', 'Pull abgebrochen, der Tank ist tot', '开怪已取消，坦克已死亡', '開怪已取消，坦克已死亡', 'Pull cancelado, el tanque ha muerto', 'Pull cancelado, el tanque murió', 'Пулл отменён, танк мёртв'),
    (1983, 'raid_prepull_not_here', 'not here', 0, 0, '여기 없음', 'absent', 'nicht hier', '不在这里', '不在這裡', 'no está aquí', 'no está aquí', 'не здесь'),
    (1984, 'raid_prepull_dead', 'dead', 0, 0, '죽음', 'mort', 'tot', '已死亡', '已死亡', 'muerto', 'muerto', 'мёртв'),
    (1985, 'raid_prepull_not_in_place', 'not in place', 0, 0, '자리에 없음', 'pas en place', 'nicht auf dem Platz', '未就位', '未就位', 'no está en su sitio', 'no está en su lugar', 'не на месте'),
    (1986, 'raid_prepull_health', '%percent% health', 0, 0, '생명력 %percent%', '%percent% de vie', '%percent% Gesundheit', '%percent%生命值', '%percent%生命值', '%percent% de salud', '%percent% de salud', '%percent% здоровья'),
    (1987, 'raid_prepull_mana', '%percent% mana', 0, 0, '마나 %percent%', '%percent% de mana', '%percent% Mana', '%percent%法力值', '%percent%法力值', '%percent% de maná', '%percent% de maná', '%percent% маны'),
    (1988, 'raid_prepull_off', 'There is no pull countdown here', 0, 0, '여기에는 풀링 초읽기가 없습니다', 'Il n''y a pas de compte à rebours pour le pull ici', 'Hier gibt es keinen Pull-Countdown', '这里没有开怪倒计时', '這裡沒有開怪倒數', 'Aquí no hay cuenta atrás para el pull', 'Aquí no hay cuenta regresiva para el pull', 'Здесь нет отсчёта до пулла'),
    (1989, 'raid_prepull_count', 'Pull in %seconds', 0, 0, '%seconds초 후 풀링', 'Pull dans %seconds', 'Pull in %seconds', '%seconds秒后开怪', '%seconds秒後開怪', 'Pull en %seconds', 'Pull en %seconds', 'Пулл через %seconds'),
    (1991, 'raid_prepull_no_places', 'No boss is waiting for a pull. Clear the other enemies around him, select him and do a ready check near him, so the bots take their places. Some bosses have no countdown', 0, 0, '풀링을 기다리는 우두머리가 없습니다. 주위의 다른 적을 처치하고, 우두머리를 대상으로 선택한 뒤 가까이에서 전투 준비 확인을 하면 봇들이 자리를 잡습니다. 초읽기가 없는 우두머리도 있습니다', 'Aucun boss n''attend de pull. Éliminez les autres ennemis autour de lui, ciblez-le et lancez un appel près de lui pour que les bots prennent leur place. Certains boss n''ont pas de compte à rebours', 'Kein Boss wartet auf einen Pull. Besiegt die anderen Gegner um ihn herum, nehmt ihn ins Ziel und startet in seiner Nähe einen Bereitschaftscheck, dann gehen die Bots auf ihre Plätze. Manche Bosse haben keinen Countdown', '没有首领在等待开怪。 请先清理首领周围的其他敌人， 选中首领并在他附近进行就位确认， 机器人就会各就各位。 有些首领没有倒计时', '沒有首領在等待開怪。 請先清理首領周圍的其他敵人， 選取首領並在他附近進行準備確認， 機器人就會各就各位。 有些首領沒有倒數', 'Ningún jefe espera un pull. Eliminad a los demás enemigos a su alrededor, seleccionadlo y haced una comprobación de preparación cerca de él para que los bots ocupen sus puestos. Algunos jefes no tienen cuenta atrás', 'Ningún jefe espera un pull. Eliminen a los demás enemigos a su alrededor, selecciónenlo y hagan una verificación de preparación cerca de él para que los bots ocupen sus puestos. Algunos jefes no tienen cuenta regresiva', 'Ни один босс не ждёт пулла. Убейте остальных врагов вокруг него, выберите его целью и проведите проверку готовности рядом с ним, тогда боты займут свои места. У некоторых боссов отсчёта нет'),
    (1992, 'raid_prepull_no_boss', 'No boss is waiting for a pull', 0, 0, '풀링을 기다리는 우두머리가 없습니다', 'Aucun boss n''attend de pull', 'Kein Boss wartet auf einen Pull', '没有首领在等待开怪', '沒有首領在等待開怪', 'Ningún jefe espera un pull', 'Ningún jefe espera un pull', 'Ни один босс не ждёт пулла'),
    (1993, 'raid_prepull_script', 'This boss starts by himself, the bots get ready for him without a count', 0, 0, '이 우두머리는 스스로 전투를 시작합니다. 봇들은 초읽기 없이 준비합니다', 'Ce boss commence de lui-même, les bots se préparent sans compte à rebours', 'Dieser Boss beginnt von selbst, die Bots machen sich ohne Countdown bereit', '这个首领会自己开始战斗，机器人不需要倒计时就会做好准备', '這個首領會自己開始戰鬥，機器人不需要倒數就會做好準備', 'Este jefe empieza por sí solo, los bots se preparan sin cuenta atrás', 'Este jefe empieza por sí solo, los bots se preparan sin cuenta regresiva', 'Этот босс начинает бой сам, боты подготовятся к нему без отсчёта'),
    (1995, 'raid_prepull_not_ready', 'Not ready: %bots. Say ''pull %seconds force'' to pull anyway', 0, 0, '준비되지 않음: %bots. 그래도 풀링하려면 ''pull %seconds force''라고 입력하세요', 'Pas prêts : %bots. Dites ''pull %seconds force'' pour pull quand même', 'Nicht bereit: %bots. Schreibt ''pull %seconds force'', um trotzdem zu pullen', '未就绪：%bots。 输入 ''pull %seconds force'' 可强制开怪', '未就緒：%bots。 輸入 ''pull %seconds force'' 可強制開怪', 'No están listos: %bots. Decid ''pull %seconds force'' para hacer pull de todos modos', 'No están listos: %bots. Digan ''pull %seconds force'' para hacer pull de todos modos', 'Не готовы: %bots. Напишите ''pull %seconds force'', чтобы всё равно начать пулл'),
    (1996, 'raid_prepull_places_left', 'The bots leave their places', 0, 0, '봇들이 자리를 떠납니다', 'Les bots quittent leur place', 'Die Bots verlassen ihre Plätze', '机器人离开了各自的位置', '機器人離開了各自的位置', 'Los bots dejan sus puestos', 'Los bots dejan sus puestos', 'Боты покидают свои места'),
    (1997, 'raid_prepull_none', 'No countdown is running', 0, 0, '진행 중인 초읽기가 없습니다', 'Aucun compte à rebours n''est en cours', 'Es läuft kein Countdown', '当前没有倒计时', '目前沒有倒數', 'No hay ninguna cuenta atrás en marcha', 'No hay ninguna cuenta regresiva en marcha', 'Отсчёт не запущен'),
    (1998, 'raid_prepull_cancelled', 'Pull cancelled', 0, 0, '풀링 취소', 'Pull annulé', 'Pull abgebrochen', '开怪已取消', '開怪已取消', 'Pull cancelado', 'Pull cancelado', 'Пулл отменён'),
    (1999, 'raid_prepull_usage', 'Say ''pull 10'' to count down from 10 (3 to 30), ''pull 10 force'' to pull with bots that aren''t ready, ''pull 0'' to cancel', 0, 0, '''pull 10''은 10부터 초읽기를 시작합니다 (3~30). ''pull 10 force''는 준비되지 않은 봇이 있어도 풀링하고, ''pull 0''은 취소합니다', 'Dites ''pull 10'' pour un compte à rebours de 10 (3 à 30), ''pull 10 force'' pour pull avec des bots qui ne sont pas prêts, ''pull 0'' pour annuler', 'Schreibt ''pull 10'' für einen Countdown ab 10 (3 bis 30), ''pull 10 force'', um auch mit Bots zu pullen, die nicht bereit sind, ''pull 0'' zum Abbrechen', '输入 ''pull 10'' 从10开始倒数（3到30）， 输入 ''pull 10 force'' 在有机器人未就绪时仍然开怪， 输入 ''pull 0'' 取消', '輸入 ''pull 10'' 從10開始倒數（3到30）， 輸入 ''pull 10 force'' 在有機器人未就緒時仍然開怪， 輸入 ''pull 0'' 取消', 'Decid ''pull 10'' para una cuenta atrás desde 10 (3 a 30), ''pull 10 force'' para hacer pull con bots que no están listos, ''pull 0'' para cancelar', 'Digan ''pull 10'' para una cuenta regresiva desde 10 (3 a 30), ''pull 10 force'' para hacer pull con bots que no están listos, ''pull 0'' para cancelar', 'Напишите ''pull 10'' для отсчёта с 10 (от 3 до 30), ''pull 10 force'', чтобы начать пулл с неготовыми ботами, ''pull 0'' для отмены');

INSERT INTO ai_playerbot_texts_chance (name, probability) VALUES
    ('raid_prepull_count', 100),
    ('raid_prepull_now', 100),
    ('raid_prepull_tank_dead', 100),
    ('raid_prepull_not_here', 100),
    ('raid_prepull_dead', 100),
    ('raid_prepull_not_in_place', 100),
    ('raid_prepull_health', 100),
    ('raid_prepull_mana', 100),
    ('raid_prepull_off', 100),
    ('raid_prepull_no_places', 100),
    ('raid_prepull_no_boss', 100),
    ('raid_prepull_script', 100),
    ('raid_prepull_not_ready', 100),
    ('raid_prepull_places_left', 100),
    ('raid_prepull_none', 100),
    ('raid_prepull_cancelled', 100),
    ('raid_prepull_usage', 100);
