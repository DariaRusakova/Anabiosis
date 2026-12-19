# Meridian

Авторская геометрия для карт L_VisualPolish и L_ThreeIslands_001. Единица измерения — сантиметр. Исходные формы и раскраска граней заданы в meridian.py с помощью Shape из eclipse.py. Сторонних моделей и текстур нет.

| Набор | Меши в /Game/VisualPolish/Meridian |
| --- | --- |
| Мощение, мосты и стены | Course, Flag, Bridge, Block, Rail, Lintel, Tread |
| Архитектура | Flute, Spire, Obelisk, Vault, Ruin |
| Скалы и кристаллы | Cinder, Scree, Escarpment, SpireRock, Keel, Glass, Crag, Reef |
| Советник | Oracle, QuillWing, Codex, Ring |

Меши имеют префикс SM_. Материалы M_Atrium, M_Choir и M_Caldera используют граф M_EclipseInlay с разными палитрами. Советник использует исходный M_EclipseInlay.

## Пересборка в UE 5.7

1. Собрать AnabiosisEditor. Из корня проекта запустить `python -B Tools/VisualPolish/meridian.py`. Промежуточные OBJ попадут в Saved/Meridian.
2. В полном редакторе выполнить Content/Python/import_meridian.py. Для замены уже импортированных мешей передать редактору `-RebuildMeridian`.
3. Сохранить правки открытых карт перед запуском Content/Python/install_meridian.py. Скрипт по очереди открывает и сохраняет обе карты. Повторять после изменения расстановки исходных объектов.
4. Проверить карту в режиме игры с `-AdvisorReview`. Для основной карты отдельно запустить `-IslandReview` и `-ShopSmoke`. Снимки сохраняются в Saved.

Исходные компоненты островов скрыты и сохраняют коллизии и навигацию. Видимые экземпляры объединены по району и модели в папке Meridian. Советник прикреплён к BP_QuestAngel. Задание и радиус взаимодействия остаются у исходного актора.

## Проверка коллизий основной карты

Для проверки в редакторской сборке запустить UnrealEditor-Cmd с проектом и аргументами `/Game/Maps/L_VisualPolish -game -IslandCollisionCheck -WalkRoutes -UseFixedTimeStep -fps=60 -nullrhi -nosound -unattended`. Дождаться завершения процесса. В журнале должно быть 32 строки ROUTE со статусом PASS и строка WALK total с failed 0. При запуске без -WalkRoutes проверяются только поверхности, проходы и наличие физического состояния.

Пол и мосты опираются на сплошные блоки. У каждой лестницы наклонная коллизия и верхняя площадка Landing_. Арки, колонны и камни используют геометрию Meridian на скрытых статических акторах. Видимые экземпляры не дублируют коллизию.
