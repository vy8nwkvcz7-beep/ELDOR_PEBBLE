#ifndef GAME_TEXT_H
#define GAME_TEXT_H
typedef struct {
 const char *level,*health,*xp,*damage,*money,*durability,*price,*shop,*inventory_empty,*owned,*equipped,*locked,*buy,*equip,*remove,*back,*unavailable,*test_heal,*test_healed,*attack,*retreat,*battle,*victory,*defeat,*flee,*reward,*level_bonus,*lvlup,*continue_label,*save_error,*test_opponent,*fight,*dead,*already,*poor,*bought,*equip_done,*hit,*block,*dodge,*you,*enemy,*offline,*locations_wait,*all_items;
 const char *slots[8];
 const char *enemy_names[10];
} GameText;
static const GameText game_text[3]={
 {"Level","Health","XP","Damage","Money","Durability","Price","Shop","Empty","Owned","Equipped","Locked","Buy","Equip","Remove","Back","Not available yet","Test restore HP","Health restored (test)","Attack","Retreat","Battle","Victory!","Defeat","Retreated","Reward","Level bonus","Level up!","OK - continue","Save failed","Test enemy","Fight","No HP. Test restore.","Already owned","Not enough money","Purchased","Equipment changed","Hit","Block","Dodge","You","Enemy","Offline","Map later","Select a category",
 {"Helmet","Breastplate","Shoulders","Bracers","Greaves","Boots","Shield","Weapon"},
 {"Rat","Zombie","Mimic","Veteran rat","Zombie","Mimic","Skeleton","Zombie","Mimic","Vicious skeleton"}},
 {"Уровень","Здоровье","Опыт","Урон","Деньги","Прочность","Цена","Лавка","Пусто","Куплено","Надето","Закрыто","Купить","Надеть","Снять","Назад","Ещё недоступно","Тест: восстановить HP","Здоровье восстановлено (тест)","Атака","Отступить","Бой","Победа!","Поражение","Отступление","Награда","За уровень","Новый уровень!","OK - далее","Ошибка записи","Тестовый моб","В бой","Нет HP. Нужно лечение.","Уже куплено","Не хватает денег","Куплено","Экипировка изменена","Удар","Блок","Уворот","Ты","Враг","Офлайн","Карта позже","Выбери категорию",
 {"Шлемы","Нагрудники","Наплечники","Наручи","Поножи","Сапоги","Щиты","Оружие"},
 {"Крыса","Зомби","Имитатор","Матёрый Крыс","Зомби","Имитатор","Скелет","Зомби","Имитатор","Злобный Скелет"}},
 {"Рівень","Здоров'я","Досвід","Шкода","Гроші","Міцність","Ціна","Крамниця","Порожньо","Придбано","Одягнено","Закрито","Купити","Одягнути","Зняти","Назад","Ще недоступно","Тест: відновити HP","Здоров'я відновлено (тест)","Атака","Відступити","Бій","Перемога!","Поразка","Відступ","Нагорода","За рівень","Новий рівень!","OK - далі","Помилка запису","Тестовий моб","До бою","Немає HP. Потрібне лікування.","Вже придбано","Бракує грошей","Придбано","Спорядження змінено","Удар","Блок","Ухилення","Ти","Ворог","Офлайн","Мапа згодом","Обери категорію",
 {"Шоломи","Нагрудники","Наплічники","Наручі","Поножі","Чоботи","Щити","Зброя"},
 {"Щур","Зомбі","Імітатор","Запеклий щур","Зомбі","Імітатор","Скелет","Зомбі","Імітатор","Лютий скелет"}}
};
#endif
