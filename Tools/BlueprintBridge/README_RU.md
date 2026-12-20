# Blueprint Bridge для Anabiosis (UE 5.7)

Плагин из `Plugins/BlueprintBridge` запускает отдельный процесс UnrealEditor-Cmd без графического интерфейса. Он читает сохранённые файлы с диска. Для сборки после изменения C++ или на новом компьютере выполните из папки Anabiosis в PowerShell

```powershell
& 'C:\Program Files\Epic Games\UE_5.7\Engine\Build\BatchFiles\Build.bat' AnabiosisEditor Win64 Development "-Project=$PWD\Anabiosis.uproject" -WaitMutex
```

## Чтение и проверка

```powershell
$bridge = '.\Tools\BlueprintBridge\Bridge.ps1'
$file = & $bridge -Asset /Game/Enemy/BP_EnemyAI
$data = Get-Content $file -Raw -Encoding UTF8 | ConvertFrom-Json
$data.graphs | Select-Object name, @{n='nodes';e={$_.nodes.Count}}
$data.messages
```

Каждый запуск выводит путь к JSON в `Saved/BlueprintBridge`. Рядом лежит журнал с тем же именем. При ошибке проверьте оба файла. Поля variables содержат собственные переменные Blueprint, graphs показывает узлы, координаты, контакты, значения и связи.

## Изменения

```powershell
& $bridge -Request .\Tools\BlueprintBridge\example.json
```

Пример создаёт в памяти Actor с событием ShowMessage. Чтобы записать результат, закройте редактор и добавьте `-Save`. Для правки существующего Blueprint укажите его путь в asset и уберите create. Один запрос обрабатывает один граф, по умолчанию EventGraph. Сначала выполните пробный запуск, проверьте сообщения компилятора и граф, затем сохраните и повторно прочитайте ассет. При ошибках компиляции запись блокируется. Предупреждения запись допускают. Перед перезаписью копия .uasset помещается в Saved/BlueprintBridge/Backups, поле backup содержит полный путь. Для отката при закрытом редакторе скопируйте этот файл поверх исходного .uasset. Для важных изменений используйте также контроль версий.

Операции в ops выполняются по порядку.

* variable добавляет переменную с name, type (bool, int, float, string) и необязательным строковым value.
* event создаёт пользовательское событие с name, branch создаёт развилку, get и set обращаются к переменной name, call вызывает доступную Blueprint функцию name из нативного class. Для новых узлов укажите уникальный id и координаты x, y.
* default задаёт строковое value свободному входу pin.
* link и unlink соединяют и разъединяют выход from и вход to. Для замены связи сначала явно разорвите старую.

Адрес контакта имеет вид `id:PinName`. Для существующего узла берите id из свежего отчёта. Псевдонимы новых узлов действуют только в текущем запросе. Используйте точные внутренние имена контактов. Инструмент рассчитан на обычные графы K2. Специализированные редакторы анимаций, виджетов и материалов не поддерживаются. Проверка компиляции не проверяет поведение в игре.
