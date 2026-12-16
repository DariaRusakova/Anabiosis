# Противники и эффекты попаданий

На карте `L_VisualPolish` компонент `UEnemyVisualComponent` оформляет варианты
`BP_EnemyAngelFlying` и `BP_EnemyDemonFast`. Те же варианты можно выбрать
тегами `FlyingAngel` и `FastDemon` у соответствующих базовых классов.
Скорость ИИ, навигация и капсула остаются под управлением исходных Blueprint.
Полёт визуальный. Шипы и вспышки не участвуют в коллизии.

## Ресурсы

Модели и клипы взяты из папок проекта `Content/assets/lowpoly_angel_knight`
и `Content/assets/blood_demon_1`. Материалы брони и крыльев, гребень
и эффект удара хранятся в `Content/VisualPolish/Encounter`.

Чтобы пересоздать модель гребня, запустите `python Tools/VisualPolish/encounter.py`
из корня репозитория. Файл появится в `Saved/Encounter/SM_CinderCrest.obj`.
Для повторного импорта запустите `Content/Python/import_encounter.py` в редакторе Unreal.
Импорт заменяет соответствующие ресурсы.
Готовые uasset хранятся в Git, при обычном открытии генерация не требуется.

## Проверка

Запуск `UnrealEditor-Cmd.exe` с путём к uproject и параметрами
`/Game/VisualPolish/L_VisualPolish -game -windowed -EncounterReview`
создаёт тестовую пару, имитирует движение, попадания и гибель, затем закрывает
игру. Кадры сохраняются в `Saved/Mobs22.png`, `Mobs33.png`, `Mobs39.png` и
`Mobs52.png`.
Для проверки боевой логики запустите отдельно `-VisualPolishSmokeTest`
вместо `-EncounterReview` и проверьте строку `VP_TEST RESULT`.
