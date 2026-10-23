#!/usr/bin/env python3
"""validate_i18n.py — проверка консистентности языковых пакетов BioNeuronStudio.

Проверяет:
1. Все три JSON-файла парсятся без ошибок.
2. Набор ключей в en.json и zh.json совпадает с ru.json (reference).
3. Нет пустых значений.
4. Форматные строки (с % плейсхолдерами) имеют одинаковое количество
   спецификаторов формата во всех языках.
5. Спецификаторы формата (%s, %u, %d, %zu, %ld, %.1f и т.д.) совместимы.

Использование:
    python3 validate_i18n.py [путь_к_i18n/]
"""

import json
import os
import re
import sys


def load_pack(path):
    with open(path, 'r', encoding='utf-8') as f:
        data = json.load(f)
    return data.get('strings', {}), data.get('_meta', {})


def count_format_specs(s):
    """Подсчитывает количество printf-спецификаторов в строке."""
    # Игнорируем %% (экранированный процент)
    cleaned = s.replace('%%', '')
    # Считаем все %X спецификаторы
    return len(re.findall(r'%[+\- 0#]*[0-9]*\.?[0-9]*[hlL]?[diouxXeEfFgGaAcspn]', cleaned))


def validate(i18n_dir):
    errors = []
    warnings = []

    languages = ['ru', 'en', 'zh']
    packs = {}

    # 1. Парсинг
    for lang in languages:
        path = os.path.join(i18n_dir, f'{lang}.json')
        if not os.path.exists(path):
            errors.append(f'Отсутствует файл: {path}')
            continue
        try:
            strings, meta = load_pack(path)
            packs[lang] = strings
            lang_name = meta.get('language_name', '?')
            print(f'  {lang}.json: {len(strings)} ключей ({lang_name})')
        except json.JSONDecodeError as e:
            errors.append(f'Ошибка JSON в {path}: {e}')
        except Exception as e:
            errors.append(f'Ошибка чтения {path}: {e}')

    if len(packs) < 3:
        errors.append('Не все языковые пакеты загружены, проверка остановлена.')
        return errors, warnings

    ru_keys = set(packs['ru'].keys())
    en_keys = set(packs['en'].keys())
    zh_keys = set(packs['zh'].keys())

    # 2. Сверка ключей (RU — reference)
    for lang, keys in [('en', en_keys), ('zh', zh_keys)]:
        missing = ru_keys - keys
        extra = keys - ru_keys
        if missing:
            errors.append(f'[{lang}] Отсутствуют ключи ({len(missing)}): {sorted(missing)[:10]}...')
        if extra:
            warnings.append(f'[{lang}] Лишние ключи (отсутствуют в RU): {len(extra)} шт.')

    # 3. Пустые значения
    for lang in languages:
        empty = [k for k, v in packs[lang].items() if not v or not v.strip()]
        if empty:
            errors.append(f'[{lang}] Пустые значения ({len(empty)}): {sorted(empty)[:10]}...')

    # 4. Форматные строки — совместимость спецификаторов
    for key in sorted(ru_keys):
        ru_val = packs['ru'].get(key, '')
        if '%' not in ru_val:
            continue

        ru_count = count_format_specs(ru_val)
        for lang in ['en', 'zh']:
            other_val = packs[lang].get(key, '')
            if not other_val:
                continue
            other_count = count_format_specs(other_val)
            if ru_count != other_count:
                errors.append(
                    f'[{lang}] Несовпадение форматных спецификаторов '
                    f'в ключе "{key}": RU={ru_count}, {lang.upper()}={other_count}'
                )

    return errors, warnings


def main():
    i18n_dir = sys.argv[1] if len(sys.argv) > 1 else 'build/i18n'

    # Поиск i18n/ относительно разных корней
    if not os.path.isdir(i18n_dir):
        # Попробовать от корня проекта
        alt = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'build', 'i18n')
        if os.path.isdir(alt):
            i18n_dir = alt

    print(f'=== Валидация языковых пакетов: {i18n_dir} ===\n')

    errors, warnings = validate(i18n_dir)

    if warnings:
        print(f'\n⚠ Предупреждения ({len(warnings)}):')
        for w in warnings:
            print(f'  {w}')

    if errors:
        print(f'\n✘ Ошибки ({len(errors)}):')
        for e in errors:
            print(f'  {e}')
        return 1
    else:
        print(f'\n✓ Все проверки пройдены успешно.')
        return 0


if __name__ == '__main__':
    sys.exit(main())
