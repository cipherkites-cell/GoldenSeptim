"""casino_layout.json -> src/layout_gen.h    usage: python gen_layout.py casino_layout.json src/layout_gen.h"""
import json, sys
L = json.load(open(sys.argv[1]))
out = ['#pragma once', '// GENERATED from casino_layout.json by gen_layout.py - do not edit by hand.',
       '// Form ids are plugin-local: look them up with TESDataHandler::LookupForm(id, kPlugin).', '#include <array>', '#include <cstdint>', '#include <string_view>', '',
       'namespace casino::layout {', 'inline constexpr std::string_view kPlugin = "GoldenSeptim.esp";',
       'struct Seat { std::uint32_t chair; float x, y, angle; };',
       'struct Table { std::string_view cell; std::uint32_t cellId; std::string_view kind; std::uint32_t table; float x, y;',
       '               int seatCount; std::array<Seat, 6> seats; bool hasDealer; float dealerX, dealerY, dealerAngle; int bet;   // bet: the table\'s one stake (0 = chosen at the table)',
       '               int dealerSeat; std::uint32_t croupier; std::array<std::uint32_t, 6> seatQuests; };   // 0.1.12: the croupier\'s chair, the croupier (ACHR), a seat quest per chair (0 = none)',
       'struct Poi { std::string_view cell; std::string_view kind; float x, y, z, w, h; };', '']
def lid(h): return '0x%06X' % (int(h, 16) & 0xFFFFFF)
rows = []
for t in L['tables']:
    seats = ', '.join('{%s, %.1ff, %.1ff, %.1ff}' % (lid(s['chair']), s['x'], s['y'], s['angle']) for s in t['seats'])
    d = t['dealer']
    sq = ', '.join(lid(q) for q in t.get('seat_quests') or [])
    rows.append('    Table{"%s", %s, "%s", %s, %.1ff, %.1ff, %d, {{%s}}, %s, %.1ff, %.1ff, %.1ff, %d, %d, %s, {{%s}}}' % (
        t['cell'], lid(t['cellId']), t['kind'], lid(t['table']), t['x'], t['y'], len(t['seats']), seats,
        'true' if d else 'false', d['x'] if d else 0, d['y'] if d else 0, d['angle'] if d else 0, t.get('bet') or 0,
        t.get('dealer_seat', -1), lid(t['croupier']) if t.get('croupier') else '0', sq))
out.append('inline constexpr std::array<Table, %d> kTables = {{' % len(rows)); out.append(',\n'.join(rows)); out.append('}};'); out.append('')
prow = ['    Poi{"%s", "%s", %.1ff, %.1ff, %.1ff, %.1ff, %.1ff}' % (p['cell'], p['kind'], p['x'], p['y'], p['z'], p['w'], p['h']) for p in L['poi']]
out.append('inline constexpr std::array<Poi, %d> kPoi = {{' % len(prow)); out.append(',\n'.join(prow)); out.append('}};')
# base forms of our own records (plugin-local), by key
out.append('')
out.append('// Base forms of our own records (ACTI / STAT / MISC / DOOR), plugin-local')
for k, v in L.get('bases', {}).items():
    if k == 'BED_VANILLA': out.append('inline constexpr std::uint32_t kBaseBed = 0x%s;   // Skyrim.esm UpperBedDouble01' % v[2:]); continue
    out.append('inline constexpr std::uint32_t kBase_%s = %s;' % (k, lid(v)))
slots = [(k, v) for k, v in L.get('bases', {}).items() if k.startswith('SLOT')]
def slot_bt(k):
    if k.startswith('SLOT_'): _, t, b = k.split('_'); return int(b), ['Dwemer', 'JarlsFortune', 'SanguinesDelight', 'EmperorsPurse', 'MoonsugarCaravan'].index(t)
    return {'SLOTS': 10}.get(k) or int(k[5:]), 0
out.append('')
out.append('// Every slot machine base: bet (gold a pull) and theme (0 Dwemer, 1 Jarl, 2 Sanguine, 3 Emperor, 4 Moonsugar)')
out.append('struct SlotBase { std::uint32_t base; int bet; int theme; };')
out.append('inline constexpr std::array<SlotBase, %d> kSlotBases = {{' % len(slots))
out.append(',\n'.join('    SlotBase{%s, %d, %d}' % ((lid(v),) + slot_bt(k)) for k, v in slots))
out.append('}};')
bases = L.get('bases', {})
def arr(name, keys, comment):
    out.append('')
    out.append('// ' + comment)
    out.append('inline constexpr std::array<std::uint32_t, %d> %s = {{ %s }};' % (len(keys), name, ', '.join(lid(bases[k]) for k in keys)))
if 'BJ_CARD_00' in bases:
    arr('kBjCards', ['BJ_CARD_%02d' % c for c in range(52)], 'blackjack cards (SkyJack models): suit * 13 + rank (swords, shields, dragons, septims; ace..king)')
    arr('kBjButtons', ['BJ_BTN_%d' % b for b in range(7)], 'blackjack buttons: hit, stand, double, less, more, deal, quit')
if 'HC1_00' in bases:   # 0.1.30e: his Hold'em standalone's themed decks (1 heroes .. 6 standard), same card order as kBjCards
    out.append('')
    out.append('// themed decks (his Cloud District Hold\'em art): [deck-1][suit * 13 + rank], 1 heroes, 2 civil war, 3 Dawnguard, 4 Dibella, 5 guilds, 6 standard')
    out.append('inline constexpr std::array<std::array<std::uint32_t, 52>, 6> kThemeCards = {{')
    out.append(',\n'.join('    {{ %s }}' % ', '.join(lid(bases['HC%d_%02d' % (d, c)]) for c in range(52)) for d in range(1, 7)))
    out.append('}};')
    arr('kThemePacks', ['HC%d_PACK' % d for d in range(1, 7)], 'the themed decks\' packs (the deck on the table)')
if 'DICE_BTN_roll' in bases:
    arr('kDiceButtons', ['DICE_BTN_' + b for b in ('roll', 'again', 'bank', 'throw', 'next', 'quit')], 'dice table buttons: roll, again, bank, throw, next, quit')
guests = sorted((k for k in bases if k.startswith('GUESTREF')), key=lambda k: int(k[8:]))   # 1.05: 100+ guests - by number
if guests:
    arr('kGuests', guests, 'the guests (persistent ACHRs, 0.1.12): they wait in the Guest Quarters, the DLL seats them at the tables')
homes = sorted((k for k in bases if k.startswith('GUESTHOME')), key=lambda k: int(k[9:]))
if homes:
    arr('kGuestHomes', homes, '0.1.32: each guest\'s home (an XMarker; same order as kGuests). 1.05: in his own room')
res = L.get('residents', [])
if res:   # 1.05: where each guest lives (same order as kGuests)
    out.append('')
    out.append('// 1.05: the resident guests - each lives in one room: role 0 = his own chair (table, seat: kTables), 1 = a spot (kSpots), 2 = wanders')
    out.append('struct Resident { std::uint32_t cellId; int role; int table; int seat; int spot; };')
    out.append('inline constexpr std::array<Resident, %d> kResidents = {{' % len(res))
    out.append(',\n'.join('    Resident{%s, %d, %d, %d, %d}' % (lid(r['cellId']), {'seat': 0, 'spot': 1, 'wander': 2}[r['role']], r['table'], r['seat'], r['spot']) for r in res))
    out.append('}};')
# 0.1.21: the Fight Club - the eight fighters and the two marks inside each ring (a bout starts the men on the marks)
fighters = sorted((k for k in bases if k.startswith('FIGHTERREF')), key=lambda k: int(k[10:]))
if fighters:
    arr('kFighters', fighters, 'the eight house fighters (persistent ACHRs): 1-4 fists, 5-8 sword')
marks = sorted(k for k in bases if k.startswith('FIGHTMARK_'))
if marks:
    arr('kFightMarks', marks, 'the marks where a bout starts: fist A, fist B, sword A, sword B (invisible XMarkers)')
homes = sorted((k for k in bases if k.startswith('FIGHTHOME')), key=lambda k: int(k[9:]))
if homes:
    arr('kFighterHomes', homes, 'each fighter\'s own spot in the corner (XMarkers): he is moved back there after a bout')
signs = sorted(k for k in bases if k.startswith('TSIGN_'))
if signs:
    out.append('')
    out.append('// the table signs (0.1.11): activate one to play at that table; kind and bet from the record name')
    out.append('struct TableSign { std::uint32_t base; std::string_view kind; int bet; };')
    out.append('inline constexpr std::array<TableSign, %d> kTableSigns = {{' % len(signs))
    for k in signs:
        kind, bet = k[len('TSIGN_'):].rsplit('_', 1)
        out.append('    TableSign{%s, "%s", %s},' % (lid(bases[k]), kind, bet))
    out.append('}};')
rooms = [p for p in L['poi'] if p['kind'] == 'guest_room']
out.append('')
out.append('// The guest rooms (CasinoQuarters): number, corridor door ref (an activator: the DLL lets in the renter), bed position, for rent?')
out.append('struct Room { int number; std::uint32_t door; float bedX, bedY; bool forRent; std::uint32_t cell; int tier; std::uint32_t doorIn; };   // 0.1.25: tier 1 Bronze, 2 Silver, 3 Gold')
out.append('inline constexpr std::array<Room, %d> kRooms = {{' % len(rooms))
out.append(',\n'.join('    Room{%d, %s, %.1ff, %.1ff, %s, %s, %d, %s}' % (p['room'], lid(p['door']), p['bed'][0], p['bed'][1], 'true' if p['use'] == 'rent' else 'false',
                                                       lid(p['room_cell']) if p.get('room_cell') else '0', p.get('tier', 1), lid(p['door_in']) if p.get('door_in') else '0') for p in rooms))
out.append('}};')
# the inner doors (activators with the dragon door model): activate = the DLL moves the player to the other side
doors = L.get('inner_doors', [])
if doors: out.append('')
if doors:
    out.append('// Inner doors (Private Bath, Music Hall, Guest Rooms): ACTI refs. The DLL moves the player to x, y, z, angle (degrees,')
    out.append('// clockwise) in the same cell. room > 0: a guest room door; corridor = the side that needs the rented room.')
    out.append('struct InnerDoor { std::uint32_t ref; float x, y, z, angle; int room; bool corridor; };')
    out.append('inline constexpr std::array<InnerDoor, %d> kInnerDoors = {{' % len(doors))
    out.append(',\n'.join('    InnerDoor{%s, %.1ff, %.1ff, %.1ff, %.1ff, %d, %s}' % (lid(d['ref']), d['x'], d['y'], d['z'], d['angle'], d['room'],
                                                                             'true' if d['corridor'] else 'false') for d in doors))
    out.append('}};')
# 0.1.16: idle-marker spots a guest can be sent to (a spot quest each: alias 0 = the guest, alias 1 = the marker)
spots = L.get('spots', [])
out.append('')
out.append('// Spots (0.1.16): kind "dance" = a free dance spot on the Pleasure Floor. marker = the idle marker ref, quest = its spot quest')
out.append('struct Spot { std::string_view cell; std::uint32_t cellId; std::string_view kind; std::uint32_t marker, quest; float x, y; };')
out.append('inline constexpr std::array<Spot, %d> kSpots = {{' % len(spots))
out.append(',\n'.join('    Spot{"%s", %s, "%s", %s, %s, %.1ff, %.1ff}' % (s['cell'], lid(s['cellId']), s['kind'], lid(s['marker']), lid(s['quest']), s['x'], s['y'])
                      for s in spots))
out.append('}};')
out.append('}  // namespace casino::layout'); out.append('')
open(sys.argv[2], 'w').write('\n'.join(out))
print('tables', len(rows), 'poi', len(prow))
