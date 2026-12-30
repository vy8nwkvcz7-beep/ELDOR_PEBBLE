"""Converts the user's own supplied tables to data. No gameplay reconstruction."""
import json, argparse
from pathlib import Path
import openpyxl

# Explicit boundaries transcribed from provided screenshots LEVEL.JAVA; first
# boundary (zero) is also present on worksheet "Прокачка".
BOUNDS=[0,100,250,470,800,1250,2000,2950,4300,6200,8900,12500,17300,23700,32300,
43400,57800,76200,99300,128000,163500,206500,258000,319000,391000,473000,567000,
673000,791000,920000,1062000,1218000,1390000,1579000,1787000,2016000,2268000,
2545000,2850000,3186000,3556000,3963000,4411000,4904000,5446000,6042000,6698000,
7420000,8214000,9087000,9999999]

def extract(path):
    w=openpyxl.load_workbook(path,data_only=True)
    sets=[dict(zip(('name','total_price','hp','damage','min_level','full_level'),r)) for r in list(w['Сеты'].values)[1:]]
    parts=[dict(zip(('set','slot','name','required_level','price','hp','damage','durability'),r)) for r in list(w['По частям'].values)[1:]]
    combos=[dict(zip(('number','hits','sequence','damage','bleeding','hp_gain'),r)) for r in list(w['Суперудары'].values)[1:]]
    observed={r[0]:r for r in list(w['Прокачка'].values)[1:]}
    monsters=[dict(zip(('player_level','name','monster_level','xp_no_elixir','copper','wins_observed'),r)) for r in list(w['Монстры'].values)[1:]]
    assert len(BOUNDS)==51 and all(a<b for a,b in zip(BOUNDS,BOUNDS[1:]))
    levels=[]
    for level,(lo,hi) in enumerate(zip(BOUNDS,BOUNDS[1:]),1):
        src=observed.get(level)
        if src:assert (lo,hi,hi-lo)==src[1:4],(level,src)
        levels.append(dict(level=level,exp_min=lo,exp_max=hi,exp_required=hi-lo,base_hp=src[4] if src else None,reported_transition_reward_copper=src[5] if src else None))
    # Preserve source totals, verify independently. No correction or inference.
    assert len(sets)==13 and len(parts)==104 and len(combos)==30 and len(monsters)==13
    for entry in sets:
        group=[x for x in parts if x['set']==entry['name']]
        assert len(group)==8 and len({x['slot'] for x in group})==8
        assert [sum(x[k] for x in group) for k in ('price','hp','damage')]==[entry[k] for k in ('total_price','hp','damage')]
        assert min(x['required_level'] for x in group)==entry['min_level']
        assert max(x['required_level'] for x in group)==entry['full_level']
    for combo in combos:
        assert combo['hits']==len(combo['sequence'].split())
    extra_path=Path(__file__).with_name('reward_observations_extra.json')
    extra=json.loads(extra_path.read_text(encoding='utf-8')) if extra_path.exists() else []
    for obs in extra:
        assert obs['total_bronze']==obs['silver']*100+obs['bronze']
    stats_path=Path(__file__).with_name('monster_level_stats.json')
    stats=json.loads(stats_path.read_text(encoding='utf-8')) if stats_path.exists() else []
    if stats:
        assert [r['level'] for r in stats]==list(range(1,29))
        assert all(r['defense']==0 and r['hp']>0 and r['damage']>0 for r in stats)
    return {
        'schema_version':5,
        'sources':{'workbook':Path(path).name,'xp_bounds':'Six user-provided LEVEL.JAVA screenshots, level 1 from worksheet Прокачка'},
        'notes':[
            'All values are direct transcriptions of the user-provided material; null means no supplied value.',
            'Equipment prices are preserved as bronze for the offline economy, per the owner; 100 bronze = 1 silver, 100 silver = 1 gold.',
            'Monster reward rows are observations, not universal rules, and must match both player and monster level.',
            'The screenshots show one playerLevel increment when expCur >= expMax. Behavior for multiple levels at once and beyond level 50 is not established.',
            'Transition reward amounts are transcribed as labelled in the workbook; when the server pays them is not specified.',
            'Combo effects are literal strings, not executable combat mechanics.',
            'Additional user-reported rewards preserve unknown monster names and experience modifiers as null; no formula inferred.'
        ],
        'levels':levels,'sets':sets,'equipment_parts':parts,'super_moves':combos,'monster_reward_observations':monsters,'additional_reward_observations':extra,
        'monster_level_stats':stats,
        'currency':{'bronze_per_silver':100,'silver_per_gold':100,'bronze_per_gold':10000},
        'initial_character':{'level':1,'hp':100,'damage':10,'money_bronze':6000,'equipment':[],'inventory':[]},
        'combat_chances_percent':{'monster_block':4,'monster_dodge':4,'player_block':9,'player_dodge':9},
        'successful_block_damage':0,
        'model_rules':{'source':'Owner-confirmed progression and estimated victory rewards for unobserved cases',
             'no_reward_if_monster_at_least_levels_below_player':5,'player_hp_per_level':20,'player_damage_per_level':2,
             'transition_reward_bronze_per_five_level_band':500,'transition_reward_attained_level':True,'transition_reward_start_level':0,'defense':0}
    }

def write(path,out):
    data=extract(path)
    out.mkdir(parents=True,exist_ok=True)
    (out/'data.json').write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    # Direct portable C representation for integer lookup, with -1 sentinel
    # for unrecorded HP/reward. No inferred progression or level-up rules.
    lines=['#ifndef ELDOR_CAPTURED_LEVELS_H','#define ELDOR_CAPTURED_LEVELS_H','#include <stdint.h>',
    'typedef struct { uint32_t exp_min, exp_max; int32_t base_hp, observed_reward_copper; } EldorLevelData;',
    '/* Index 0 corresponds to level 1; -1 means unknown. */',
    'static const EldorLevelData ELDOR_LEVEL_DATA[50] = {']
    for r in data['levels']:
        hp=r['base_hp'] if r['base_hp'] is not None else -1
        reward=r['reported_transition_reward_copper'] if r['reported_transition_reward_copper'] is not None else -1
        lines.append(f' {{{r["exp_min"]}u, {r["exp_max"]}u, {hp}, {reward}}}, /* {r["level"]} */')
    lines.extend(['};','#endif',''])
    (out/'captured_levels.h').write_text('\n'.join(lines),encoding='utf-8')
    lines=['/* Generated directly from owner-supplied monster stats and reward observations. */',
           'static const MonsterStat monster_levels[28] = {']
    for r in data['monster_level_stats']:
        lines.append(f" {{{r['hp']}, {r['damage']}, -1}}, /* {r['level']} */")
    lines.extend(['};','typedef struct { uint8_t player,level; const char *name; uint32_t xp,bronze; } KnownReward;',
                  'static const KnownReward observed[] = {'])
    for r in data['monster_reward_observations']:
        name=json.dumps(r['name'],ensure_ascii=False)
        lines.append(f" {{{r['player_level']}, {r['monster_level']}, {name}, {r['xp_no_elixir']}u, {r['copper']}u}},")
    lines.extend(['};',''])
    (out/'balance_inputs.h').write_text('\n'.join(lines),encoding='utf-8')
    catalog=['/* User-supplied shop catalog. Prices are bronze. */','#ifndef ELDOR_CATALOG_DATA_H','#define ELDOR_CATALOG_DATA_H','#include <stdint.h>',
             'typedef struct { const char *name; uint32_t total_price; uint16_t hp,damage; uint8_t min_level,full_level; } EldorSetData;',
             'typedef struct { const char *name; uint32_t price; uint16_t hp,damage,durability; uint8_t set_index,slot_index,required_level; } EldorItemData;',
             '/* Slots: helmet, breastplate, shoulders, bracers, pants, boots, shield, weapon. */',
             'static const EldorSetData ELDOR_SETS[13] = {']
    sets=data['sets']; parts=data['equipment_parts']
    set_names=[r['name'] for r in sets]
    slots=['Шлем','Нагрудник','Наплечники','Наручи','Поножи','Сапоги','Щит','Оружие']
    for r in sets:
        catalog.append(' {'+json.dumps(r['name'],ensure_ascii=False)+', '+', '.join(str(r[k]) for k in ('total_price','hp','damage','min_level','full_level'))+'},')
    catalog.extend(['};','static const EldorItemData ELDOR_ITEMS[104] = {'])
    for r in parts:
        vals=[r[k] for k in ('price','hp','damage','durability')]+[set_names.index(r['set']),slots.index(r['slot']),r['required_level']]
        catalog.append(' {'+json.dumps(r['name'],ensure_ascii=False)+', '+', '.join(map(str,vals))+'},')
    catalog.extend(['};','#endif',''])
    (out/'catalog_data.h').write_text('\n'.join(catalog),encoding='utf-8')
    print(f"Validated {len(data['levels'])} levels, {len(data['sets'])} sets, {len(data['equipment_parts'])} items, {len(data['super_moves'])} combos, {len(data['monster_reward_observations'])} observations.")
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('xlsx',type=Path)
    p.add_argument('--out',type=Path,default=Path('.'))
    a=p.parse_args();write(a.xlsx,a.out)
