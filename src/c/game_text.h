#ifndef GAME_TEXT_H
#define GAME_TEXT_H
typedef struct {
 const char *level,*health,*xp,*damage,*money,*durability,*price,*shop,*inventory_empty,*owned,*equipped,*locked,*buy,*equip,*remove,*back,*unavailable,*test_heal,*test_healed,*attack,*retreat,*battle,*victory,*defeat,*flee,*reward,*level_bonus,*lvlup,*continue_label,*save_error,*test_opponent,*fight,*dead,*already,*poor,*bought,*equip_done,*hit,*block,*dodge,*you,*enemy,*offline,*locations_wait,*all_items;
 const char *slots[9]; /* the last: scrolls */
 const char *info,*menu,*ok,*cancel,*choose,*backpack,*turn,*super,*new_super,*super_strikes,*buy_question,*poison,*burn,*bleeding,*fight_tab,*found,*unknown,*cloak,*chance;
} GameText;
static const GameText game_text[3]={
 {"Level","Health","XP","Damage","Money","Durability","Price","Shop","Empty","Owned","Equipped","Locked","Buy","Equip","Remove","Back","Not available yet","Heal","Health restored","Attack","Retreat","Battle","Victory!","Defeat","Retreated","Reward","Level bonus","Level up!","OK - continue","Save failed","Test enemy","Attack","No health left. The temple brings you back.","Already owned","Not enough money","Purchased","Equipment changed","Hit","Block","Dodge","You","Enemy","Offline","Map later","Select a category",
 {"Helmet","Breastplate","Shoulders","Bracers","Greaves","Boots","Shield","Weapon","Scrolls"},
 "Info","Menu","OK","Cancel","Select","Backpack","Strike","Super strike","New super strike","Super strikes","Do you really want to buy","Poison","Burn","Bleeding","Fight","Found","Not discovered","Cloak","Chance"},
 {"Уровень","Здоровье","Опыт","Урон","Деньги","Прочность","Цена","Лавка","Пусто","Куплено","Надето","Закрыто","Купить","Надеть","Снять","Назад","Ещё недоступно","Исцелиться","Здоровье восстановлено","Атака","Отступить","Бой","Победа!","Поражение","Отступление","Награда","За уровень","Новый уровень!","OK - далее","Ошибка записи","Тестовый моб","Напасть","Здоровья нет. Вернуть его можно в храме.","Уже куплено","Не хватает денег","Куплено","Экипировка изменена","Удар","Блок","Уворот","Ты","Враг","Офлайн","Карта позже","Выбери категорию",
 {"Шлемы","Нагрудники","Наплечники","Наручи","Поножи","Сапоги","Щиты","Оружие","Свитки"},
 "Информация","Меню","Ок","Отмена","Выбрать","Рюкзак","Ход","Суперудар","Новый суперудар","Суперудары","Вы действительно хотите купить","Отравление","Ожог","Кровотечение","Бой","Найдено","Не открыт","Плащ","Вероятность"},
 {"Рівень","Здоров'я","Досвід","Шкода","Гроші","Міцність","Ціна","Крамниця","Порожньо","Придбано","Одягнено","Закрито","Купити","Одягнути","Зняти","Назад","Ще недоступно","Зцілитися","Здоров'я відновлено","Атака","Відступити","Бій","Перемога!","Поразка","Відступ","Нагорода","За рівень","Новий рівень!","OK - далі","Помилка запису","Тестовий моб","Напасти","Здоров'я немає. Повернути його можна в храмі.","Вже придбано","Бракує грошей","Придбано","Спорядження змінено","Удар","Блок","Ухилення","Ти","Ворог","Офлайн","Мапа згодом","Обери категорію",
 {"Шоломи","Нагрудники","Наплічники","Наручі","Поножі","Чоботи","Щити","Зброя","Сувої"},
 "Інформація","Меню","Ок","Скасувати","Обрати","Рюкзак","Хід","Суперудар","Новий суперудар","Суперудари","Ви дійсно хочете купити","Отруєння","Опік","Кровотеча","Бій","Знайдено","Не відкрито","Плащ","Ймовірність"}
};
#endif
