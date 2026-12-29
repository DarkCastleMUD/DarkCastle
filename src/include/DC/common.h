#pragma once
#include <qcontainerfwd.h> // for QStringList
#include <qtypes.h>        // for quint64
#include <QString>         // for QString
#include <cstdint>         // for uint_fast8_t
#include <string>          // for string
#include "DC/types.h"
template <typename Key, typename T>
class QMap;

enum class attribute_t : uint_fast8_t
{
  UNDEFINED = 0,
  STRENGTH = 1,
  DEXTERITY = 2,
  INTELLIGENCE = 3,
  WISDOM = 4,
  CONSTITUTION = 5
};

enum class position_t : uint_fast8_t
{
  DEAD = 0,
  STUNNED = 3,
  SLEEPING = 4,
  RESTING = 5,
  SITTING = 6,
  FIGHTING = 7,
  STANDING = 8
};

enum class inet_protocol_family_t
{
  UNKNOWN,
  TCP4,
  TCP6,
  UNRECOGNIZED
};

enum class vault_search_type
{
  UNDEFINED,
  KEYWORD,
  LEVEL,
  MIN_LEVEL,
  MAX_LEVEL,
  CLASS
};

enum class cmd_t
{
  UNDEFINED,   // 0
  NORTH,       // 1
  EAST,        // 2
  SOUTH,       // 3
  WEST,        // 4
  UP,          // 5
  DOWN,        // 6
  BELLOW,      // 8
  DEFAULT,     // 9
  TRACK,       // 10
  PALM,        // 10
  SAY,         // 11
  LOOK,        // 12
  BACKSTAB,    // 13
  SBS,         // 14
  ORCHESTRATE, // 15
  REPLY,       // 16
  WHISPER,     // 17
  GLANCE,      // 20
  FLEE,        // 28
  ESCAPE,      // 29
  PICK,        // 35
  STOCK,       // 56
  BUY,         // 56
  SELL,        // 57
  VALUE,       // 58
  LIST,        // 59
  ENTER,       // 60
  CLIMB,       // 60
  DESIGN,      // 62
  PRICE,       // 65
  REPAIR,      // 66
  READ,        // 67
  REMOVE,      // 69
  ERASE,       // 70
  ESTIMATE,    // 71
  REMORT,      // 80
  REROLL,      // 81
  CHOOSE,      // 82
  CONFIRM,     // 83
  CANCEL,      // 84
  SLIP,        // 87
  GIVE,        // 88
  DROP,        // 89
  DONATE,      // 90
  QUIT,        // 91
  SACRIFICE,   // 92
  PUT,         // 93
  OPEN,        // 98
  EDITOR,      // 100
  FORCE,       // 123
  WRITE,       // 128
  WATCH,       // 155
  PRACTICE,    // 164
  TRAIN,       // 165
  PROFESSION,  // 166
  GAIN,        // 171
  BALANCE,     // 172
  DEPOSIT,     // 173
  WITHDRAW,    // 174
  CLEAN,       // 177
  PLAY,        // 178
  FINISH,      // 179
  VETERNARIAN, // 180
  FEED,        // 181
  ASSEMBLE,    // 182
  PAY,         // 183
  RESTRING,    // 184
  PUSH,        // 185
  PULL,        // 186
  LEAVE,       // 187
  TREMOR,      // 188
  BET,         // 189
  INSURANCE,   // 190
  DOUBLE,      // 191
  STAY,        // 192
  SPLIT,       // 193
  HIT,         // 194
  LOOT,        // 195
  GTELL,       // 200
  CTELL,       // 201
  SETVOTE,     // 202
  VOTE,        // 203
  VEND,        // 204
  FILTER,      // 205
  EXAMINE,     // 206
  GAG,         // 207
  IMMORT,      // 208
  IMPCHAN,     // 209
  TELL,        // 210
  TELLH,       // 211
  PRIZE,       // 999
  OTHER,       // 999
  TELL_REPLY,  // 9999
  GAZE,        // 1820
  SAVE_SILENTLY,
  ONEWAY,
  TWOWAY,
  MLOCATE_CHARACTER,
  FEAR,
  PAGING_HELP,
  QUEST_CANCEL,
  QUEST_START,
  QUEST_FINISH,
  QUEST_LIST,
  GOLEMSCORE,
  FSCORE,
  REDEEM
};

enum class search_error
{
  invalid_input,
  not_found
};

enum class load_status_t
{
  unknown,  // default unknown value
  success,  // successfully loaded something
  missing,  // not found
  error,    // error loading
  bad_input // bad input
};

bool operator!(load_status_t ls);

typedef int command_return_t;
typedef int (*command_gen1_t)(CharacterPtr ch, const char *argument, cmd_t cmd);
typedef command_return_t (*command_gen2_t)(CharacterPtr ch, std::string argument, cmd_t cmd);
typedef command_return_t (Character::*command_gen3_t)(QStringList arguments, cmd_t cmd);
typedef command_return_t (Character::*command_special_t)(QString arguments, cmd_t cmd);
typedef quint64 level_t;
typedef QMap<QString, QString> aliases_t;

[[nodiscard]] inline constexpr bool isSet(auto flag, auto bit)
{
  return flag & bit;
};

command_return_t do_mscore(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_huntstart(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_huntclear(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);

command_return_t do_metastat(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_findfix(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_reload(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_abandon(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_accept(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_acfinder(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_action(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_addnews(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_addRoom(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_advance(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_areastats(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_awaymsgs(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_archive(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_autojoin(CharacterPtr ch, std::string argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_unban(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_ambush(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_appraise(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_assemble(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_release(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_jab(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_areas(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_at(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_auction(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_ban(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_bash(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_batter(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_battlecry(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_battlesense(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_beacon(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_beep(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_behead(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_berserk(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_bladeshield(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_bloodfury(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_boot(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_boss(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_brace(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_brew(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_bug(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_bullrush(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_cast(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_channel(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_check(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_chpwd(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_cinfo(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_circle(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_clans(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_clear(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_clearaff(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_climb(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_close(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_cmotd(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_ctax(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_cwithdraw(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_cbalance(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_colors(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_config(CharacterPtr ch, QStringList arguments, cmd_t cmd);
command_return_t do_consent(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_consider(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_count(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_cpromote(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_crazedassault(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_credits(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_cripple(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_deathstroke(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_debug(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_deceit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_defenders_stance(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_disarm(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_disband(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_disconnect(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_dmg_eq(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_donate(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_drop(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_eagle_claw(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_echo(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_setvote(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_vote(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_enter(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_equipment(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_eyegouge(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_examine(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_exits(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_export(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_ferocity(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_fighting(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_fill(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_find(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_findpath(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_findPath(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_fire(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_flee(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
/* DO_FUN  do_fly; */
command_return_t do_focused_repelance(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_follow(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_forage(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_found(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_free_animal(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_freeze(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_fsave(CharacterPtr ch, std::string argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_get(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_global(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_golem_score(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_guild(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_install(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_reload_help(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_hindex(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_hedit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_grab(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_group(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_gtrans(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_guard(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_harmtouch(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_help(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mortal_help(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_hide(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_highfive(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_hitall(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_holylite(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_home(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_idea(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_identify(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_imotd(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_imbue(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_incognito(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_index(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_info(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_initiate(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_innate(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_instazone(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_insult(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_inventory(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
auto do_joinarena(CharacterPtr ch, const char *argument, cmd_t cmd) -> command_return_t;
command_return_t do_ki(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_kill(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_knockback(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
// command_return_t do_land (CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_layhands(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_leaderboard(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_leadership(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_leave(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_levels(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);

command_return_t do_linkdead(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_listAllPaths(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_listPathsByZone(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_listproc(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_load(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_medit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mortal_set(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
// command_return_t do_motdload (CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_msave(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_procedit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpbestow(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpstat(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_opedit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_eqmax(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_opstat(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_lock(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_log(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_look(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_make_camp(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_matrixinfo(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_maxes(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mlocate(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_move(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_motd(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpretval(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpasound(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpat(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpdamage(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpecho(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpechoaround(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpechoaroundnotbad(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpechoat(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpforce(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpgoto(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpjunk(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpkill(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mphit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpsetmath(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpaddlag(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpmload(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpoload(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mppause(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mppeace(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mppurge(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpteachskill(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpsetalign(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpthrow(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpothrow(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mptransfer(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpxpreward(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mpteleport(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_murder(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_name(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_natural_selection(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_newPath(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_news(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_noemote(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_nohassle(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_noname(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t generic_command(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);

command_return_t do_oclone(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_mclone(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_offer(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_olocate(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_oneway(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_onslaught(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_open(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_order(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_orchestrate(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_osave(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_pardon(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_pathpath(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_peace(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_perseverance(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_pick(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_plats(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_pocket(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_poisonmaking(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_pour(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_poof(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_possess(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_practice(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_profession(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_primalfury(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_promote(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_prompt(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_lastprompt(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_processes(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_psay(CharacterPtr ch, std::string argument, cmd_t cmd = cmd_t::DEFAULT);
// command_return_t do_pshopedit (CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_pview(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_punish(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_purge(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_purloin(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_put(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_qedit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_quaff(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_quest(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_qui(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_quivering_palm(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_quit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_rage(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_random(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_range(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_rdelete(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_read(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_recite(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_redirect(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_redit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_remove(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_rent(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_reply(CharacterPtr ch, std::string argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_repop(CharacterPtr ch, std::string argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_report(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_rest(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_restore(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_retreat(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_return(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_revoke(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_rsave(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_rstat(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_sacrifice(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_scan(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_score(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_scribe(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_sector(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_sedit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_send(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_set(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_showhunt(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_skills(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_social(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_songs(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_stromboli(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);

command_return_t do_headbutt(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_show(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_showbits(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_silence(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_stupid(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_sing(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_sip(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_sit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_slay(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_sleep(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_slip(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_smite(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_sneak(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_spells(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_sqedit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_stalk(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_stand(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_stat(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_steal(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_stealth(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_story(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_string(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_stun(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_suicide(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_switch(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_tactics(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_tame(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_taste(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_teleport(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_tellhistory(CharacterPtr ch, std::string argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_testhand(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_testhit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_testport(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_testuser(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_thunder(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_tick(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_time(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_title(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_transfer(CharacterPtr ch, std::string argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_triage(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_trip(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_typo(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_unarchive(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_unlock(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_use(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_varstat(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_vault(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_vend(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_version(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_visible(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_vitalstrike(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_wear(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_weather(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_where(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_whoarena(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_whoclan(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_whogroup(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_whosolo(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_wield(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_fakelog(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_wiz(CharacterPtr ch, std::string argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_wizinvis(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_wizlist(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_wizlock(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_world(CharacterPtr ch, std::string args, cmd_t cmd);
command_return_t do_write_skillquest(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_write(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_zedit(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_zoneexits(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_editor(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
command_return_t do_pursue(CharacterPtr ch, const char *argument, cmd_t cmd = cmd_t::DEFAULT);
