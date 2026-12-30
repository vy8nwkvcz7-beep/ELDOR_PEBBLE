#ifndef GAME_TEXT_H
#define GAME_TEXT_H
typedef struct {
 const char *level,*health,*xp,*damage,*money,*durability,*price,*shop,*inventory_empty,*owned,*equipped,*locked,*buy,*equip,*remove,*back,*unavailable,*test_heal,*test_healed,*attack,*retreat,*battle,*victory,*defeat,*flee,*reward,*level_bonus,*lvlup,*continue_label,*save_error,*test_opponent,*fight,*dead,*already,*poor,*bought,*equip_done,*hit,*block,*dodge,*you,*enemy,*offline,*locations_wait,*all_items;
 const char *slots[9]; /* the last: scrolls */
 const char *info,*menu,*ok,*cancel,*choose,*backpack,*turn,*super,*new_super,*super_strikes,*buy_question,*poison,*burn,*bleeding,*fight_tab,*found,*unknown,*cloak,*chance;
 const char *enemies[MOB_COUNT];
 const char *scrolls[GAME_SCROLLS];
 const char *cloaks[GAME_CLOAKS];
} GameText;
static const GameText game_text[3]={
 {"Level","Health","XP","Damage","Money","Durability","Price","Shop","Empty","Owned","Equipped","Locked","Buy","Equip","Remove","Back","Not available yet","Heal","Health restored","Attack","Retreat","Battle","Victory!","Defeat","Retreated","Reward","Level bonus","Level up!","OK - continue","Save failed","Test enemy","Attack","No health left. The temple brings you back.","Already owned","Not enough money","Purchased","Equipment changed","Hit","Block","Dodge","You","Enemy","Offline","Map later","Select a category",
 {"Helmet","Breastplate","Shoulders","Bracers","Greaves","Boots","Shield","Weapon","Scrolls"},
 "Info","Menu","OK","Cancel","Select","Backpack","Strike","Super strike","New super strike","Super strikes","Do you really want to buy","Poison","Burn","Bleeding","Fight","Found","Not discovered","Cloak","Chance",
 {"Rat","Veteran Rat","Skeleton","Vicious Skeleton","Lizard","Red Lizard","Stone Golem","Ice Golem","Mechanoid Soldier","Mechanoid Guard","Minotaur","Minotaur Butcher","Orc Scout","Orc Warrior","Orc Shaman","Lich","Supreme Lich","Dark Guard","Dark Knight","Zorg","Griffin","Battle Zorg","Battle Griffin","Hydra","Swamp Hydra","Cave Hydra","Green Dragon","Red Dragon","Zombie","Mimic"},
 {"Weak health scroll","Medium health scroll","Mighty health scroll","Weak poison scroll","Medium poison scroll","Mighty poison scroll","Weak fireball scroll","Medium fireball scroll","Mighty fireball scroll","Weak lightning scroll","Medium lightning scroll","Mighty lightning scroll","Archmage's health scroll","Archmage's poison scroll","Archmage's fireball scroll","Archmage's lightning scroll"},
 {"Cloak of Power","Cloak Fire Storm","Cloak Bloody Rage","Cloak Vampire"}},
 {"Уровень","Здоровье","Опыт","Урон","Деньги","Прочность","Цена","Лавка","Пусто","Куплено","Надето","Закрыто","Купить","Надеть","Снять","Назад","Ещё недоступно","Исцелиться","Здоровье восстановлено","Атака","Отступить","Бой","Победа!","Поражение","Отступление","Награда","За уровень","Новый уровень!","OK - далее","Ошибка записи","Тестовый моб","Напасть","Здоровья нет. Вернуть его можно в храме.","Уже куплено","Не хватает денег","Куплено","Экипировка изменена","Удар","Блок","Уворот","Ты","Враг","Офлайн","Карта позже","Выбери категорию",
 {"Шлемы","Нагрудники","Наплечники","Наручи","Поножи","Сапоги","Щиты","Оружие","Свитки"},
 "Информация","Меню","Ок","Отмена","Выбрать","Рюкзак","Ход","Суперудар","Новый суперудар","Суперудары","Вы действительно хотите купить","Отравление","Ожог","Кровотечение","Бой","Найдено","Не открыт","Плащ","Вероятность",
 {"Крыса","Матёрый Крыс","Скелет","Злобный Скелет","Ящер","Красный Ящер","Каменный Голем","Ледяной Голем","Механойд солдат","Механойд страж","Минотавр","Минотавр палач","Орк разведчик","Орк воин","Орк шаман","Лич","Верховный Лич","Темный страж","Темный рыцарь","Зорг","Грифон","Боевой зорг","Боевой грифон","Гидра","Болотная гидра","Пещерная гидра","Зеленый Дракон","Красный Дракон","Зомби","Имитатор"},
 {"Слабый свиток здоровья","Средний свиток здоровья","Мощный свиток здоровья","Слабый свиток отравления","Средний свиток отравления","Мощный свиток отравления","Слабый свиток фаербола","Средний свиток фаербола","Мощный свиток фаербола","Слабый свиток молнии","Средний свиток молнии","Мощный свиток молнии","Свиток здоровья архимага","Свиток отравления архимага","Свиток фаербола архимага","Свиток молнии архимага"},
 {"Плащ Силы","Плащ Огненный шторм","Плащ Кровавая ярость","Плащ Вампир"}},
 {"Рівень","Здоров'я","Досвід","Шкода","Гроші","Міцність","Ціна","Крамниця","Порожньо","Придбано","Одягнено","Закрито","Купити","Одягнути","Зняти","Назад","Ще недоступно","Зцілитися","Здоров'я відновлено","Атака","Відступити","Бій","Перемога!","Поразка","Відступ","Нагорода","За рівень","Новий рівень!","OK - далі","Помилка запису","Тестовий моб","Напасти","Здоров'я немає. Повернути його можна в храмі.","Вже придбано","Бракує грошей","Придбано","Спорядження змінено","Удар","Блок","Ухилення","Ти","Ворог","Офлайн","Мапа згодом","Обери категорію",
 {"Шоломи","Нагрудники","Наплічники","Наручі","Поножі","Чоботи","Щити","Зброя","Сувої"},
 "Інформація","Меню","Ок","Скасувати","Обрати","Рюкзак","Хід","Суперудар","Новий суперудар","Суперудари","Ви дійсно хочете купити","Отруєння","Опік","Кровотеча","Бій","Знайдено","Не відкрито","Плащ","Ймовірність",
 {"Щур","Запеклий Щур","Скелет","Лютий Скелет","Ящір","Червоний Ящір","Кам'яний Голем","Крижаний Голем","Механоїд солдат","Механоїд страж","Мінотавр","Мінотавр кат","Орк розвідник","Орк воїн","Орк шаман","Ліч","Верховний Ліч","Темний страж","Темний лицар","Зорг","Грифон","Бойовий зорг","Бойовий грифон","Гідра","Болотяна гідра","Печерна гідра","Зелений Дракон","Червоний Дракон","Зомбі","Імітатор"},
 {"Слабкий сувій здоров'я","Середній сувій здоров'я","Потужний сувій здоров'я","Слабкий сувій отруєння","Середній сувій отруєння","Потужний сувій отруєння","Слабкий сувій фаєрбола","Середній сувій фаєрбола","Потужний сувій фаєрбола","Слабкий сувій блискавки","Середній сувій блискавки","Потужний сувій блискавки","Сувій здоров'я архімага","Сувій отруєння архімага","Сувій фаєрбола архімага","Сувій блискавки архімага"},
 {"Плащ Сили","Плащ Вогняний шторм","Плащ Кривава лють","Плащ Вампір"}}
};
#endif
