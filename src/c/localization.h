#ifndef ELDOR_LOCALIZATION_H
#define ELDOR_LOCALIZATION_H

typedef enum { ENGLISH=0, RUSSIAN=1, UKRAINIAN=2, LANGUAGE_COUNT=3 } Language;
typedef enum { BUILDINGS=0, CHARACTER, INVENTORY, LOCATIONS, SETTINGS, TAB_COUNT } Tab;

typedef struct {
 const char *tabs[TAB_COUNT];
 const char *short_tabs[TAB_COUNT];
 const char *buildings[11];
 const char *no_data;
 const char *ok_back;
 const char *language;
 const char *select_language;
 const char *language_saved;
 const char *language_not_saved;
} Strings;

/* All interface strings are centralized here. The original screenshots
   did not contain two complete proper names; these remain abbreviated. */
static const Strings locales[LANGUAGE_COUNT]={
 {
  {"Buildings","Character","Inventory","Locations","Settings"},
  {"Bldgs","Char.","Inv.","Loc.","Set."},
  {"Tavern \"Quiet...\"","Town Square","Combat School","Smithy",
   "Sultanate","Arena","Old Kh...'s Shop","Junk Dealer Kum","Barber","Temple","Bestiary"},
  "No data","OK / Back","Language","OK - select","Saved","Not saved"
 },
 {
  {"Здания","Персонаж","Инвентарь","Локации","Настройки"},
  {"Зд.","Перс.","Инв.","Лок.","Настр."},
  {"Таверна \"Тихий с...","Центральная площадь","Школа боя","Кузница",
   "Султанат","Арена","Лавка старого Х...","Старьевщик Кум","Цирюльня","Храм","Бестиарий"},
  "Нет данных","OK / Назад","Язык","OK - выбрать","Сохранено","Не сохранено"
 },
 {
  {"Будівлі","Персонаж","Інвентар","Локації","Налаштування"},
  {"Буд.","Перс.","Інв.","Лок.","Нал."},
  {"Таверна \"Тихий с...","Центральна площа","Школа бою","Кузня",
   "Султанат","Арена","Крамниця старого Х...","Лахмітник Кум","Цирульня","Храм","Бестіарій"},
  "Немає даних","OK / Назад","Мова","OK - обрати","Збережено","Не збережено"
 }
};
static const char *language_names[LANGUAGE_COUNT]={"English","Русский","Українська"};
#endif
