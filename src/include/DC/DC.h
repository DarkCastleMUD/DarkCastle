#pragma once
/*
 * Copyright 2017-2023 Jared H. Hudson
 * Licensed under the LGPL.
 */
#define SAVE_DIR "../save"
#define BSAVE_DIR "../bsave"
#define QSAVE_DIR "../save/qdata"
#define NEWSAVE_DIR "../newsave"
#define ARCHIVE_DIR "../archive"
#define MOB_DIR "../MOBProgs/"
#define BAN_FILE "banned.txt"
#define SHOP_DIR "../lib/shops"
#define PLAYER_SHOP_DIR "../lib/playershops"
#define FORBIDDEN_NAME_FILE "../lib/forbidden_names.txt"
#define SKILL_QUEST_FILE "../lib/skill_quests.txt"
#define FAMILIAR_DIR "../familiar"
#define FOLLOWER_DIR "../follower"
#define VAULT_DIR "../vaults"

// TODO - Remove tinyworld.shp and divide the stops up into some meaningful
//        format in their own directory like the world/mob/obj files
#define SHOP_FILE "tinyworld.shp"

#define WEBPAGE_FILE "webresponse.txt"
#define GREETINGS1_FILE "greetings1.txt"
#define GREETINGS2_FILE "greetings3.txt"
#define GREETINGS3_FILE "greetings4.txt"
#define GREETINGS4_FILE "greetings5.txt"
#define CREDITS_FILE "credits.txt"
#define MOTD_FILE "../lib/motd.txt"
#define IMOTD_FILE "motdimm.txt"
#define STORY_FILE "story.txt"
#define TIME_FILE "time.txt"
#define IDEA_LOG "ideas.log"
#define TYPO_LOG "typos.log"
#define MESS_FILE "messages.txt"
#define MESS2_FILE "messages2.txt"
#define SOCIAL_FILE "social.txt"
#define HELP_KWRD_FILE "help_key.txt"
#define HELP_PAGE_FILE "help.txt"
#define INFO_FILE "info.txt"
#define LOCAL_WHO_FILE "onlinewho.txt"

#define WEB_WHO_FILE "/srv/www/www.dcastle.org/htdocs/onlinewho.txt"
#define WEB_AUCTION_FILE "/srv/www/www.dcastle.org/htdocs/auctions.txt"
#define NEW_HELP_FILE "new_help.txt"
#define WEB_HELP_FILE "/srv/www/www.dcastle.org/htdocs/webhelp.txt"
#define NEW_HELP_PAGE_FILE "new_help_screen.txt"
#define NEW_IHELP_PAGE_FILE "new_ihelp_screen.txt"
#define LEADERBOARD_FILE "leaderboard.txt"
#define QUEST_FILE "quests.txt"
#define WEBCLANSLIST_FILE "webclanslist.txt"
#define HTDOCS_DIR "/srv/www/www.dcastle.org/htdocs/"

#define PLAYER_DIR "player/"
#define BUG_LOG "bug.log"
#define GOD_LOG "god.log"
#define MORTAL_LOG "mortal.log"
#define SOCKET_LOG "socket.log"
#define PLAYER_LOG "player.log"
#define WORLD_LOG "world.log"
#define ARENA_LOG "arena.log"
#define CLAN_LOG "clan.log"
#define OBJECTS_LOG "objects.log"
#define QUEST_LOG "quest.log"
#define VAULT_LOG "vault.log"

#define WORLD_INDEX_FILE u"worldindex"_s
#define ZONE_INDEX_FILE u"zoneindex"_s
#define PLAYER_SHOP_INDEX u"playershopindex"_s

#define WORLD_INDEX_FILE_TINY u"worldindex.tiny"_s
#define ZONE_INDEX_FILE_TINY u"zoneindex.tiny"_s

#define VAULT_INDEX_FILE u"../vaults/vaultindex"_s
#define VAULT_INDEX_FILE_TMP u"../vaults/vaultindex.tmp"_s

#include <netinet/in.h>
#include <qcompare.h>
#include <math.h>
#include <qchar.h>
#include <qcontainerfwd.h>
#include <qhostaddress.h>
#include <qiterator.h>
#include <qlist.h>
#include <qrandom.h>
#include <qswap.h>
#include <qtmetamacros.h>
#include <qtypes.h>
#include <qvariant.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/select.h>
#include <set>
#include <unordered_set>
#include <unordered_map>
#include <string>
#include <map>
#include <expected>
#include <type_traits>
#include <QSharedPointer>
#include <QCoreApplication>
#include <QMap>
#include <QString>
#include <QtHttpServer/QHttpServer>
#include <QtConcurrent/QtConcurrent>
#include <sstream>
#include <vector>

#include "DC/DC_global.h"
#include "DC/token.h"
#include "DC/class.h"
#include "DC/common.h"
#include "DC/dcstdio.h"
#include "DC/obj.h"
#include "DC/structs.h"

typedef quint64 vnum_t;
typedef quint64 rnum_t;
typedef int32_t legacy_rnum_t;
typedef qint64 level_diff_t;
typedef QMap<QString, bool> joining_t;

typedef QList<QString> hints_t;
#include "DC/types.h"
#include "DC/levels.h"
#include "DC/Trace.h"
#include "DC/SSH.h"
#include "DC/Zone.h"
#include "DC/Shops.h"
#include "DC/room.h"
#include "DC/Database.h"
#include "DC/Command.h"
#include "DC/shop.h"
#include "DC/Index.h"

class Connection;
class clan_data;
class QHttpServerRequest;
class QTextStream;

using namespace Qt::StringLiterals;
using special_function = int (*)(CharacterPtr, ObjectPtr, cmd_t, const char *, CharacterPtr);

typedef std::set<CharacterPtr> character_list_t;
typedef std::set<CharacterPtr>::iterator character_list_i;

typedef std::set<ObjectPtr> obj_list_t;
typedef std::set<int> client_descriptor_list_t;
typedef client_descriptor_list_t::iterator client_descriptor_list_i;

typedef std::set<int> server_descriptor_list_t;
typedef server_descriptor_list_t::iterator server_descriptor_list_i;

typedef QList<in_port_t> port_list_t;
typedef port_list_t::iterator port_list_i;

typedef std::unordered_map<CharacterPtr, Trace> death_list_t;
typedef std::unordered_map<CharacterPtr, Trace> free_list_t;
typedef quint64 zone_t;
typedef quint64 room_t;
typedef quint64 gold_t;
typedef std::map<vnum_t, special_function> special_function_list_t;
// class Zone;
typedef QMap<zone_t, Zone> zones_t;

/* element in monster and object index-tables   */

class World
{
  DCPtr dc_{};

public:
  World(DCPtr dc) : dc_(dc) {}
  Room &operator[](room_t room_key);
};

class bestowable_god_commands_type
{
public:
  QString name{}; // name of command
  int16_t num{};  // ID # of command
  bool testcmd{}; // true = test command, false = normal command
};

class command_lag
{
public:
  command_lag *next;
  CharacterPtr ch;
  cmd_t cmd_number;
  int lag;
};

class Arena
{
public:
  static constexpr room_t ARENA_LOW = 14600;
  static constexpr room_t ARENA_HIGH = 14680;
  static constexpr room_t ARENA_DEATHTRAP = 14680;

  enum class Types
  {
    NORMAL,
    CHAOS,
    POTATO,
    PRIZE,
    HP,
    PLAYER_FREE,
    PLAYER_NOT_FREE
  };

  enum class Statuses
  {
    CLOSED,
    OPENED
  };

  auto Low(void) const -> level_t { return low_; }
  auto High(void) const -> level_t { return high_; }
  auto Number(void) const -> quint64 { return number_; }
  auto CurrentNumber(void) const -> quint64 { return current_number_; }
  auto IncrementCurrentNumber(void) -> void { current_number_++; }
  auto HPLimit(void) const -> quint64 { return hp_limit_; }
  auto Type(void) const -> Types { return type_; }
  auto Status(void) const -> Statuses { return status_; }
  auto EntryFee(void) const -> gold_t { return entry_fee_; }

  auto isNormal(void) const -> bool { return Type() == Types::NORMAL; }
  auto isChaos(void) const -> bool { return Type() == Types::CHAOS; }
  auto isPotato(void) const -> bool { return Type() == Types::POTATO; }
  auto isPrize(void) const -> bool { return Type() == Types::PRIZE; }
  auto isHP(void) const -> bool { return Type() == Types::HP; }
  auto isPlayerFree(void) const -> bool { return Type() == Types::PLAYER_FREE; }
  auto isPlayerNotFree(void) const -> bool { return Type() == Types::PLAYER_NOT_FREE; }

  auto isOpened(void) const -> bool { return Status() == Statuses::OPENED; }
  auto isClosed(void) const -> bool { return Status() == Statuses::CLOSED; }

private:
  level_t low_{};
  level_t high_{};
  quint64 number_{};
  quint64 current_number_{};
  quint64 hp_limit_{};
  Types type_{};
  Statuses status_{};
  gold_t entry_fee_{};
};

#define auction_duration 1209600
#define AUC_MIN_PRICE 1000
#define AUC_MAX_PRICE 2000000000

ObjectPtr ticket_object_load(QMap<unsigned int, class AuctionTicket>::iterator Item_it, int ticket);

enum ListOptions
{
  LIST_ALL = 0,
  LIST_MINE,
  LIST_PRIVATE,
  LIST_BY_NAME,
  LIST_BY_LEVEL,
  LIST_BY_SLOT,
  LIST_BY_SELLER,
  LIST_BY_CLASS,
  LIST_BY_RACE,
  LIST_RECENT
};

enum AuctionStates
{
  AUC_FOR_SALE = 0,
  AUC_EXPIRED,
  AUC_SOLD,
  AUC_DELETED
};

class AuctionTicket
{
public:
  int vitem;
  QString item_name;
  unsigned int price;
  QString seller;
  QString buyer;
  AuctionStates state;
  unsigned int end_time;
  ObjectPtr obj;
};
class Character;

class AuctionHouse
{
public:
  AuctionHouse(QString in_file);
  AuctionHouse();
  ~AuctionHouse();
  void CollectTickets(CharacterPtr ch, unsigned int ticket = 0);
  void CancelAll(CharacterPtr ch);
  void AddItem(CharacterPtr ch, ObjectPtr obj, unsigned int price, QString buyer);
  void RemoveTicket(CharacterPtr ch, unsigned int ticket);
  void BuyItem(CharacterPtr ch, unsigned int ticket);
  void ListItems(CharacterPtr ch, ListOptions options, QString name, unsigned int to, unsigned int from);
  void CheckExpire();
  void Identify(CharacterPtr ch, unsigned int ticket);
  void AddRoom(CharacterPtr ch, room_t room);
  void RemoveRoom(CharacterPtr ch, room_t room);
  void ListRooms(CharacterPtr ch);
  void HandleRename(CharacterPtr ch, QString old_name, QString new_name);
  void HandleDelete(QString name);
  void CheckForSoldItems(CharacterPtr ch);
  bool IsAuctionHouse(room_t room);
  void DoModify(CharacterPtr ch, unsigned int ticket, unsigned int new_price);
  void ShowStats(CharacterPtr ch);
  void Save();
  void Load();
  [[nodiscard]] unsigned int getItemsPosted(void) { return ItemsPosted; }
  void setItemsPosted(unsigned int items_posted) { ItemsPosted = items_posted; }

private:
  unsigned int ItemsPosted;
  unsigned int ItemsExpired;
  unsigned int ItemsSold;
  unsigned int TaxCollected;
  unsigned int Revenue;
  unsigned int UncollectedGold;
  unsigned int ItemsActive;
  void ParseStats();
  bool CanSellMore(CharacterPtr ch);
  bool IsOkToSell(ObjectPtr obj);
  bool IsWearable(CharacterPtr ch, int vnum);
  bool IsNoTrade(int vnum);
  bool IsSeller(QString in_name, QString seller);
  bool IsExist(QString name, int vnum);
  bool IsClass(int vnum, QString isclass);
  bool IsRace(int vnum, QString israce);
  bool IsName(QString name, int vnum);
  bool IsSlot(QString slot, int vnum);
  bool IsLevel(unsigned int to, unsigned int from, int vnum);
  QMap<int, int> auction_rooms;
  unsigned int cur_index;
  QString file_name;
  QMap<unsigned int, AuctionTicket> Items_For_Sale;
};

class wizlist_info
{
  QString name_;
  level_t level_ = {};

public:
  wizlist_info(QString name, level_t level) : name_(name), level_(level) {}
  QString getName(void) const { return name_; }
  void setName(QString name) { name_ = name; }
  level_t getLevel(void) const { return level_; }
  void setLevel(level_t level) { level_ = level; }
};

enum class create_error
{
  unknown_error,
  index_full,
  entry_exists
};

class send_tokens_return
{
public:
  QString str;
  int retval;
};

class act_return
{
public:
  QString str;
  int retval;
};
act_return act(const char *str, CharacterPtr ch, ObjectPtr obj, void *vict_obj, int16_t destination, int16_t flags);
act_return act(const char *str, CharacterPtr ch, ObjectPtr obj, QString keyword, int16_t destination, int16_t flags);
act_return act(QString str, CharacterPtr ch, ObjectPtr obj, void *vict_obj, int16_t destination, int16_t flags);
act_return act(const std::string &str, CharacterPtr ch, ObjectPtr obj, void *vict_obj, int16_t destination, int16_t flags);

class act_input
{
public:
  const char *str{};
  CharacterPtr ch{};
  ObjectPtr obj{};
  void *vict_obj{};
  int16_t destination{};
  int16_t flags{};
  QString keyword{};
};

class DC_EXPORT DC : public QCoreApplication
{
  Q_OBJECT
  // Favor reference semantics over pointer semantics
public:
  class config
  {
  public:
    config(int argc = {}, char **argv = {})
        : argc_(argc), argv_(argv) {}
    int argc_{};
    char **argv_{};
    bool sql = true;
    port_list_t telnet_ports;
    port_list_t ssh_ports;
    bool allow_imp_password = false;
    bool verbose_mode = false;
    bool test_mobs = false;
    bool test_objs = false;
    bool test_world = false;
    bool bport = false;
    bool check_syntax = false;
    bool stderr_timestamp = true;
    bool allow_multi = false;
    bool allow_newstatsys = false;
    bool testing = false;
    QString library_directory = DEFAULT_LIBRARY_PATH;
    QString leaderboard_check;
    QString primary_implementor_;
    bool isPrimaryImplementor(QString name);
    bool isPrimaryImplementor(CharacterPtr ch);
  } cf;

  enum LogChannel
  {
    LOG_BUG = 1U,
    LOG_PRAYER = 1U << 1,
    LOG_GOD = 1U << 2,
    LOG_MORTAL = 1U << 3,
    LOG_SOCKET = 1U << 4,
    LOG_MISC = 1U << 5,
    LOG_PLAYER = 1U << 6,
    CHANNEL_GOSSIP = 1U << 7,
    CHANNEL_AUCTION = 1U << 8,
    CHANNEL_INFO = 1U << 9,
    CHANNEL_TRIVIA = 1U << 10,
    CHANNEL_DREAM = 1U << 11,
    CHANNEL_CLAN = 1U << 12,
    CHANNEL_NEWBIE = 1U << 13,
    CHANNEL_SHOUT = 1U << 14,
    LOG_WORLD = 1U << 15,
    LOG_ARENA = 1U << 16,
    LOG_CLAN = 1U << 17,
    LOG_WARNING = 1U << 18,
    LOG_HELP = 1U << 19,
    LOG_DATABASE = 1U << 20,
    LOG_OBJECTS = 1U << 21,
    CHANNEL_TELL = 1U << 22,
    CHANNEL_HINTS = 1U << 23,
    LOG_VAULT = 1U << 24,
    LOG_QUEST = 1U << 25,
    LOG_DEBUG = 1U << 26
  };
  Q_ENUM(LogChannel);

  enum mprog_ifs
  {
    eUNKNOWN,
    eRAND,
    eRAND1K,
    eAMTITEMS,
    eNUMPCS,
    eNUMOFMOBSINWORLD,
    eNUMOFMOBSINROOM,
    eISPC,
    eISWIELDING,
    eISWEAPPRI,
    eISWEAPSEC,
    eISNPC,
    eISGOOD,
    eISNEUTRAL,
    eISEVIL,
    eISWORN,
    eISFIGHT,
    eISTANK,
    eISIMMORT,
    eISCHARMED,
    eISFOLLOW,
    eISSPELLED,
    eISAFFECTED,
    eHITPRCNT,
    eWEARS,
    eCARRIES,
    eNUMBER,
    eTEMPVAR,
    eISMOBVNUMINROOM,
    eISOBJVNUMINROOM,
    eCANSEE,
    eHASDONEQUEST1,
    eINSAMEZONE,
    eCLAN,
    eISDAYTIME,
    eISRAINING,
    eNUMOFOBJSINWORLD
  };
  Q_ENUM(mprog_ifs)

  enum class IfReturnType
  {
    TRUE = 1,
    FALSE = 0,
    ILLEGAL = -1
  };
  Q_ENUM(IfReturnType)

  static constexpr room_t SORPIGAL_BANK_ROOM = 3005;
  static constexpr room_t NOWHERE = 0UL;
  static constexpr vnum_t INVALID_VNUM = 0UL;
  static constexpr quint64 PASSES_PER_SEC = 100;
  static constexpr quint64 PULSE_TIMER = 1 * PASSES_PER_SEC;
  static constexpr quint64 PULSE_MOBILE = 4 * PASSES_PER_SEC;
  static constexpr quint64 PULSE_OBJECT = 4 * PASSES_PER_SEC;
  static constexpr quint64 PULSE_VIOLENCE = 2 * PASSES_PER_SEC;
  static constexpr quint64 PULSE_BARD = 1 * PASSES_PER_SEC;
  static constexpr quint64 PULSE_TENSEC = 10 * PASSES_PER_SEC;
  static constexpr quint64 PULSE_WEATHER = 45 * PASSES_PER_SEC;
  static constexpr quint64 PULSE_TIME = 60 * PASSES_PER_SEC;
  static constexpr quint64 PULSE_REGEN = 15 * PASSES_PER_SEC;
  static constexpr quint64 PULSE_SHORT = 1; // Pulses all the time.
  static constexpr int16_t PULSES_TO_RETURN_HOME = (10 * 60 * PASSES_PER_SEC) / PULSE_MOBILE;
  static constexpr level_t MAX_MORTAL_LEVEL = 60ULL;
  static constexpr quint64 PER_IP_CONNECTION_LIMIT = 20;
  static constexpr auto MAX_MOBS_SAME_VNUM = 100U;
  static const QString HINTS_FILE_NAME;
  static const QString DEFAULT_LIBRARY_PATH;
  static const QStringList connected_states;
  static const QStringList dirs;
  static const QList<bestowable_god_commands_type> bestowable_god_commands;
  static const QMap<QString, mprog_ifs> ifcheck;
  static const QList<class set_data> set_list;
  static const QList<class spell_info_type> spell_info;

  Connection *descriptor_list = {}; /* master desc list */
  server_descriptor_list_t telnet_server_descriptor_list;
  server_descriptor_list_t ssh_server_descriptor_list;
  client_descriptor_list_t client_descriptor_list;
  character_list_t character_list;
  death_list_t death_list;
  obj_list_t active_obj_list;
  obj_list_t obj_free_list;
  std::unordered_set<CharacterPtr> shooting_list;
  special_function_list_t mob_non_combat_functions;
  special_function_list_t mob_combat_functions;
  special_function_list_t obj_non_combat_functions;
  special_function_list_t obj_combat_functions;
  free_list_t free_list;
  DC_SSH::SSH ssh;
  fd_set telnet_readfds = {};
  fd_set telnet_writefds = {};
  fd_set telnet_exceptfds = {};
  fd_set ssh_readfds = {};
  fd_set ssh_writefds = {};
  fd_set ssh_exceptfds = {};
  zones_t zones = {};
  QHash<room_t, Room> rooms;
  class World world = World(this);
  clan_data *clan_list{};
  clan_data *end_clan_list{};
  QHash<vnum_t, class obj_index_data> obj_index;
  QHash<vnum_t, class mob_index_data> mob_index;
  world_file_list_t world_file_list{}; // List of the world files
  world_file_list_t mob_file_list{};   // List of the mob files
  world_file_list_t obj_file_list{};   // List of the obj files
  ObjectPtr object_list = 0;           // the global linked list of obj's
  class pulse_data *bard_list = 0;     // global l-list of bards
  int top_of_helpt = 0;                // top of help index table
  int new_top_of_helpt = 0;            // top of help index table
  room_t top_of_world_alloc = 0;       // index of last alloc'd memory in world
  room_t top_of_world = 0;
  int total_rooms = 0; // total amount of rooms in memory
  AuctionHouse TheAuctionHouse;
  QList<wizlist_info> wizlist;
  QMap<QString, redeem_t> redeem_sessions = {};
  message_list fight_messages[MAX_MESSAGES]; /* fighting messages   */

  static QString getBuildVersion();
  static QString getBuildTime();
  static DC *getInstance();

  void logmisc(QString message);
  zone_t getRoomZone(room_t room_nr);
  QString getZoneName(zone_t zone_key);
  void setZoneClanOwner(zone_t zone_key, int clan_key);
  void setZoneClanGold(zone_t zone_key, gold_t gold);
  void setZoneTopRoom(zone_t zone_key, room_t room_key);
  void setZoneBottomRoom(zone_t zone_key, room_t room_key);
  void setZoneModified(zone_t zone_key);
  void setZoneNotModified(zone_t zone_key);
  void incrementZoneDiedTick(zone_t zone_key);
  void resetZone(zone_t zone_key, Zone::ResetType reset_type = Zone::ResetType::normal);
  ObjectPtr getObject(vnum_t vnum);
  void findLibrary(void);
  int create_one_room(CharacterPtr ch, int vnum);
  void update_wizlist(CharacterPtr ch);
  void do_godlist(void);
  void write_wizlist(std::stringstream &filename);
  void write_wizlist(std::string filename);
  void write_wizlist(const char filename[]);
  explicit DC(int &argc, char **argv);
  explicit DC(config c);
  void setup(void);
  DC(const DC &) = delete; // non-copyable
  DC(DC &&) = delete;      // and non-movable
  DC &operator=(const DC &) = delete;
  DC &operator=(DC &&) = delete;
  void main_loop2(void);
  void removeDead(void);
  void handleShooting(void);
  void init_game(void);
  void boot_db(void);
  void boot_zones(void);
  void boot_world(void);
  void write_one_zone(FILEPtr fl, zone_t zone_key);
  zone_t read_one_zone(FILEPtr fl, QString zone_filename);
  room_t read_one_room(QTextStream &fl, world_file_list_itemPtr world_file_list_item);
  void load_hints(void);
  void save_hints(void);
  void send_hint(void);
  void assign_mobiles(void);
  bool authenticate(QString username, QString password, quint64 level = 0);
  bool authenticate(const QHttpServerRequest &request, quint64 level = 0);
  void crash_hotboot(void);
  void sendAll(QString message);
  bool isAllowedHost(QHostAddress host);
  act_return act(act_input input);
  void perform_violence(void);

  Database getDatabase(void) { return database_; }
  Database db(void) { return database_; }
  command_lag *getCommandLag(void) const { return command_lag_list_; }
  void setCommandLag(command_lag *cl) { command_lag_list_ = cl; }

  [[nodiscard]] inline QString currentType(void) { return current_type_; }
  void currentType(QString current_type) { current_type_ = current_type; }

  [[nodiscard]] inline QString currentName(void) { return current_name_; }
  void currentName(QString current_name) { current_name_ = current_name; }

  [[nodiscard]] inline vnum_t currentVNUM(void) { return current_VNUM_; }
  void currentVNUM(vnum_t current_VNUM) { current_VNUM_ = current_VNUM; }

  [[nodiscard]] inline QString currentFilename(void) { return current_filename_; }
  void currentFilename(QString current_filename) { current_filename_ = current_filename; }

  void current(QString current_type, QString current_name, vnum_t current_VNUM, QString current_filename)
  {
    currentType(current_type);
    currentName(current_name);
    currentVNUM(current_VNUM);
    currentFilename(current_filename);
  }

  [[nodiscard]] inline QString current(void)
  {
    return QStringLiteral("%1:%2:%3:%4").arg(currentType()).arg(currentName()).arg(QString::number(currentVNUM())).arg(currentFilename());
  }

  void logverbose(QString str, quint64 god_level = 0, DC::LogChannel type = DC::LogChannel::LOG_MISC, CharacterPtr vict = nullptr);
  [[nodiscard]] quint64 getConnectionLimit(void) { return PER_IP_CONNECTION_LIMIT; }

  void clean_socials_from_memory(void);
  void remove_all_mobs_from_world(void);
  void remove_all_objs_from_world(void);
  void free_zones_from_memory(void);
  void free_clans_from_memory(void);
  void set_zone_saved_zone(room_t room);
  void set_zone_modified_zone(room_t room);
  [[nodiscard]] auto findWorldFileWithVNUM(vnum_t vnum) -> std::expected<world_file_list_itemPtr, search_error>;
  void set_zone_modified(vnum_t mob, world_file_list_t &list);
  void set_zone_modified_world(room_t room);
  void set_zone_modified_mob(vnum_t mob);
  void set_zone_modified_obj(vnum_t obj);
  void set_zone_saved(vnum_t mob, world_file_list_t &list);
  void set_zone_saved_world(room_t room);
  void set_zone_saved_mob(vnum_t vnum);
  void set_zone_saved_obj(vnum_t vnum);
  void free_world_from_memory(void);
  void free_mobs_from_memory(void);
  void free_objs_from_memory(void);
  void free_messages_from_memory(void);
  void free_hsh_tree_from_memory(void);
  void free_help_from_memory(void);
  void free_emoting_objects_from_memory(void);
  void free_game_portals_from_memory(void);
  void free_ban_list_from_memory(void);
  void free_buff_pool_from_memory(void);
  void load_vaults(void);
  void testing_load_vaults(void);
  void reload_vaults(void);
  void load_corpses(void);
  int write_hotboot_file(void);
  int load_hotboot_descs(void);
  vnum_t getObjectVNUM(ObjectPtr obj, bool *ok = nullptr);
  void add_mobspec(vnum_t vnum);
  CharacterPtr read_mobile(int nr, FILEPtr fl);
  ObjectPtr read_object(int nr, FILEPtr fl, bool zz);
  ObjectPtr read_object(int nr, QTextStream &fl, bool zz);

  // void load_entities(QHash<vnum_t, class mob_index_data> &index);
  // void DC::load_entities(QHash<vnum_t, class mob_index_data> &index)
  // void DC::load_entities(QHash<vnum_t, class obj_index_data> &index)
  template <typename T>
  void load_entities(T &index)
  {
    logverbose(QStringLiteral("Opening index."));

    // index::mapped_type
    auto index_filename = T::mapped_type::indexFilename;
    if (cf.test_mobs)
      index_filename = index_filename + u".tiny"_s;

    auto index_stream = dc_fopen(index_filename, "r");
    if (!index_stream)
    {
      logmisc(QStringLiteral("Could not open index file."));
      abort();
    }
    logverbose(u"Reading '%1' for list of mobile files."_s.arg(index_filename));

    // note, we don't worry about free'ing temp, cause it's held in the "mob_file_list"
    for (auto filename = T::mapped_type::read_next_file(index_stream);
         filename.isEmpty() == false;
         filename = T::mapped_type::read_next_file(index_stream))
    {
      logverbose(filename);

      auto stream = dc_fopen(filename, "r");
      if (!stream)
      {
        perror(qPrintable(filename));
        logf(IMMORTAL, DC::LogChannel::LOG_BUG, "load_entities: could not open mob file: %s", qPrintable(filename));
        abort();
      }

      auto pItem = T::mapped_type::new_file_item(filename);

      for (;;)
      {
        vnum_t vnum{};
        char buf[80]{};
        if (dc_fgets(buf, 80, stream))
        {
          if (*buf == '#')
          { /* allocate new_new cell */
            sscanf(buf, "#%llu", &vnum);
            index[vnum].vnum(vnum);
            index[vnum].qty = 0;
            index[vnum].non_combat_func = 0;
            index[vnum].combat_func = 0;
            index[vnum].mobprogs = {};
            index[vnum].mobspec = {};
            index[vnum].progtypes = 0;
            index[vnum].source = pItem;
            pItem->enableVNUM(vnum);
            currentVNUM(index[vnum].vnum());

            if constexpr (std::is_same_v<T, QHash<vnum_t, class mob_index_data>>)
            {
              if (!(index[vnum].mob = read_mobile(vnum, stream)))
                logbug(u"Unable to load mobile %1!\n"_s.arg(index[vnum].vnum()));
            }
            else if constexpr (std::is_same_v<T, QHash<vnum_t, class obj_index_data>>)
            {
              if (!(index[vnum].item = read_object(vnum, stream, false)))
                logbug(u"Unable to load object %1!\n"_s.arg(index[vnum].vnum()));
            }
          }
          else if (*buf == '$') /* EOF */
            break;
        }
        else
        {
          logmisc(u"Bad char (%1)"_s.arg(buf));
          abort();
        }
      }
    }

    for (const auto &vnum : mob_index.keys())
      add_mobspec(vnum);
  }

  // void load_objects(QHash<vnum_t, class obj_index_data> &index);
  CharacterPtr clone_mobile(vnum_t vnum);
  auto create_blank_item(vnum_t vnum) -> std::expected<vnum_t, create_error>;
  auto create_blank_mobile(vnum_t vnum) -> std::expected<vnum_t, create_error>;
  void game_test_init(void);
  void heartbeat(void);
  void finish_hotboot(void);
  load_status_t load_char_obj(Connection *d, QString name);
  bool has_vault_access(QString owner, class vault_data *vault);
  bool has_vault_access(CharacterPtr ch, class vault_data *vault);
  void update_mprog_throws(void);
  CharacterPtr initiate_oproc(CharacterPtr ch, ObjectPtr obj);
  int oprog_catch_trigger(ObjectPtr obj, int catch_num, char *var, int opt, CharacterPtr actor, ObjectPtr obj2, void *vo, CharacterPtr rndm);
  int oprog_rand_trigger(ObjectPtr item);
  int oprog_arand_trigger(ObjectPtr item);
  void mobile_activity(void);
  static QMap<QString, mprog_ifs> load_ifchecks(void);
  IfReturnType mprog_do_ifchck(char *ifchck, CharacterPtr mob, CharacterPtr actor, ObjectPtr obj, void *vo, CharacterPtr rndm);
  char *mprog_process_if(char *ifchck, char *com_list, CharacterPtr mob, CharacterPtr actor, ObjectPtr obj, void *vo, CharacterPtr rndm, class mprog_throw_type *thrw = nullptr);
  void mprog_translate(char ch, char *t, CharacterPtr mob, CharacterPtr actor, ObjectPtr obj, void *vo, CharacterPtr rndm);
  int mprog_process_cmnd(char *cmnd, CharacterPtr mob, CharacterPtr actor, ObjectPtr obj, void *vo, CharacterPtr rndm);
  void mprog_driver(char *com_list, CharacterPtr mob, CharacterPtr actor, ObjectPtr obj, void *vo, class mprog_throw_type *thrw, CharacterPtr rndm);
  void translate_value(char *leftptr, char *rightptr, int16_t **vali, uint32_t **valui, QString **valstr, int64_t **vali64, quint64 **valui64, int8_t **valb, CharacterPtr mob, CharacterPtr actor, ObjectPtr obj, void *vo, CharacterPtr rndm, QString &valqstr);

  // MOBProgs prototypes
  int mprog_wordlist_check(QString arg, CharacterPtr mob, CharacterPtr actor, ObjectPtr object, void *vo, int type, bool reverse = false);
  void mprog_percent_check(CharacterPtr mob, CharacterPtr actor, ObjectPtr object, void *vo, int type);
  int mprog_act_trigger(std::string buf, CharacterPtr mob, CharacterPtr ch, ObjectPtr obj, void *vo);
  int mprog_bribe_trigger(CharacterPtr mob, CharacterPtr ch, int amount);
  int mprog_entry_trigger(CharacterPtr mob);
  int mprog_give_trigger(CharacterPtr mob, CharacterPtr ch, ObjectPtr obj);
  int mprog_fight_trigger(CharacterPtr mob, CharacterPtr ch);
  int mprog_hitprcnt_trigger(CharacterPtr mob, CharacterPtr ch);
  int mprog_death_trigger(CharacterPtr mob, CharacterPtr killer);
  int mprog_random_trigger(CharacterPtr mob);
  int mprog_arandom_trigger(CharacterPtr mob);
  int mprog_catch_trigger(CharacterPtr mob, int catch_num, char *var, int opt, CharacterPtr actor, ObjectPtr obj, void *vo, CharacterPtr rndm);
  int mprog_attack_trigger(CharacterPtr mob, CharacterPtr ch);
  int mprog_load_trigger(CharacterPtr mob);
  int mprog_damage_trigger(CharacterPtr mob, CharacterPtr ch, int amount);
  bool is_in_game(CharacterPtr ch);
  send_tokens_return send_tokens(TokenList *tokens, CharacterPtr ch, ObjectPtr obj, void *vch, int flags, CharacterPtr to, QString keyword);
  void send_damage(char const *, CharacterPtr, ObjectPtr, CharacterPtr, char const *, char const *, int);
  void send_damage(QString buf, CharacterPtr, ObjectPtr, CharacterPtr, QString dmg, QString buf2, int);
  void dam_message(int dam, CharacterPtr ch, CharacterPtr vict, int w_type, int32_t modifier);
  int damage(CharacterPtr ch, CharacterPtr victim, int dam, int weapon_type, int attacktype, int weapon = {}, bool is_death_prog = false, ObjectPtr obj = {});
  void update_characters(void);
  void checkConsecrate(int);

  act_return act(const char *str, CharacterPtr ch, ObjectPtr obj, void *vict_obj, int16_t destination, int16_t flags)
  {
    return ::act(str, ch, obj, vict_obj, destination, flags);
  }
  act_return act(const char *str, CharacterPtr ch, ObjectPtr obj, QString keyword, int16_t destination, int16_t flags)
  {
    return ::act(str, ch, obj, keyword, destination, flags);
  }
  act_return act(QString str, CharacterPtr ch, ObjectPtr obj, void *vict_obj, int16_t destination, int16_t flags)
  {
    return ::act(str, ch, obj, vict_obj, destination, flags);
  }
  act_return act(const std::string &str, CharacterPtr ch, ObjectPtr obj, void *vict_obj, int16_t destination, int16_t flags)
  {
    return ::act(str, ch, obj, vict_obj, destination, flags);
  }

  ~DC(void)
  {
    remove_all_mobs_from_world();
    remove_all_objs_from_world();
    clean_socials_from_memory();
    free_zones_from_memory();
    free_clans_from_memory();
    free_world_from_memory();
    free_mobs_from_memory();
    free_objs_from_memory();
    free_messages_from_memory();
    free_hsh_tree_from_memory();
    wizlist.clear();
    free_help_from_memory();
    shop_index.clear();
    free_emoting_objects_from_memory();
    free_game_portals_from_memory();
    free_ban_list_from_memory();
    free_buff_pool_from_memory();
    removeDead();
  }

  QRandomGenerator random_;
  QMap<quint64, Shop> shop_index;
  CVoteData DCVote;

  QString last_processed_cmd = {};
  QString last_char_name = {};
  room_t last_char_room = {};
  Commands CMD_;
  Arena arena_;

private:
  timeval last_time_ = {}, delay_time_ = {}, now_time_ = {};
  hints_t hints_;
  Shops shops_;
  QList<QHostAddress> host_list_ = {QHostAddress("127.0.0.1")};
  Database database_;
  command_lag *command_lag_list_{};
  QString current_type_;
  QString current_name_;
  vnum_t current_VNUM_{};
  QString current_filename_;
  room_t last_top_vnum_{};

  void game_loop_init(void);
  void game_loop(void);
  int init_socket(in_port_t port);
  int exceeded_connection_limit(Connection *new_conn);
  void nanny(class Connection *d, QString arg = u""_s);
  void object_activity(quint64 pulse_type);
};
void logentry(QString str, quint64 god_level = 0, DC::LogChannel type = DC::LogChannel::LOG_MISC, CharacterPtr vict = nullptr);
void logf(int level, DC::LogChannel type, const char *arg, ...);
void logf(int level, DC::LogChannel type, QString arg);
int send_to_gods(QString message, quint64 god_level, DC::LogChannel type);
void produce_coredump(void *ptr = 0);

template <typename T>
T number(T from, T to, QRandomGenerator *rng = &(DC::getInstance()->random_))
{
  if (from == to)
  {
    return to;
  }

  if (from > to)
  {

    logentry(QStringLiteral("BACKWARDS usage: number(%1, %2)!").arg(from).arg(to));
    produce_coredump();
    return to;
  }

  if (std::is_unsigned<T>::value)
  {
    return rng->bounded(static_cast<quint64>(from), static_cast<quint64>(to + 1));
  }
  else if (std::is_signed<T>::value)
  {
    return rng->bounded(static_cast<qint64>(from), static_cast<qint64>(to + 1));
  }
}

extern std::vector<std::string> continent_names;

void renum_world(void);
void renum_zone_table(void);

union varg_t
{
  CharacterPtr ch;
  clan_t clan;
  class player_data *player;
  class table_data *table;
  class machine_data *machine;
  class wheel_data *wheel;
};

typedef void TIMER_FUNC(varg_t arg1, void *arg2, void *arg3);

class timer_data
{
public:
  int timeleft{};
  timer_data *next{};
  varg_t arg1{};
  QVariant var_arg1{};
  void *arg2{};
  void *arg3{};
  TIMER_FUNC *function{};
};

void clear_hunt(varg_t arg1, void *arg2, void *arg3);
void clear_hunt(varg_t arg1, CharacterPtr arg2, void *arg3);

auto get_bestow_command(QString command_name) -> std::expected<bestowable_god_commands_type, search_error>;
#define REMOVE_BIT(var, bit) ((var) = (var) & ~(bit))

auto &operator>>(auto &in, Room &room)
{
  room_t room_nr = {};
  char *temp = {};
  char ch = 0;
  int dir = 0;
  zone_t zone_nr = {};

  ch = fread_char(in);

  if (ch != '$')
  {
    room_nr = fread_int(in, 0, 1000000);
    temp = fread_string(in, 0);

    if (room_nr)
    {
      /*
      DC::getInstance()->currentVNUM(room_nr);
      DC::getInstance()->currentType("Room");
      DC::getInstance()->currentName(temp);

      if (room_nr >= DC::getInstance()->top_of_world_alloc)
      {
        DC::getInstance()->top_of_world_alloc = room_nr + 200;
      }

      if (DC::getInstance()->top_of_world < room_nr)
        DC::getInstance()->top_of_world = room_nr;
      */

      room.paths = 0;
      room.number = room_nr;
      room.name = temp;
    }
    char *description = fread_string(in, 0);
    if (room_nr)
    {
      room.description = description;
      room.nTracks = 0;
      room.tracks = 0;
      room.last_track = 0;
      room.denied = 0;
      // DC::getInstance()->total_rooms++;
    }
    // Ignore recorded zone number since it may not longer be valid
    fread_int(in, -1, 64000); // zone nr

    if (room_nr)
    {
      // Go through the zone table until room.number is
      // in the current zone.

      bool found = false;
      zone_t zone_nr = {};
      for (auto [zone_key, zone] : DC::getInstance()->zones.asKeyValueRange())
      {
        if (zone.getBottom() <= room.number && zone.getTop() >= room.number)
        {
          found = true;
          zone_nr = zone_key;
          break;
        }
      }
      if (!found)
      {
        // QString error = QStringLiteral("Room %1 is outside of any zone.").arg(room_nr);
        // logentry(error);
        // logentry(QStringLiteral("Room outside of ANY zone.  ERROR"), IMMORTAL, DC::LogChannel::LOG_BUG);
      }
      else
      {
        auto &zone = DC::getInstance()->zones[zone_nr];
        if (room_nr >= zone.getBottom() && room_nr <= zone.getTop())
        {
          if (room_nr < zone.getRealBottom() || zone.getRealBottom() == 0)
          {
            zone.setRealBottom(room_nr);
          }
          if (room_nr > zone.getRealTop() || zone.getRealTop() == 0)
          {
            zone.setRealTop(room_nr);
          }
        }
        room.zone = zone_nr;
      }
    }

    uint32_t room_flags = fread_bitvector(in, -1, 2147483467);

    if (room_nr)
    {
      room.room_flags = room_flags;
      if (isSet(room.room_flags, NO_ASTRAL))
      {
        REMOVE_BIT(room.room_flags, NO_ASTRAL);
      }

      // This bitvector is for runtime and not stored in the files, so just initialize it to 0
      room.temp_room_flags = 0;
    }

    int sector_type = fread_int(in, -1, 64000);

    if (room_nr)
    {
      room.sector_type = sector_type;
      room.funct = 0;
      room.contents = 0;
      room.people = 0;
      room.light = 0; /* Zero light sources */

      for (size_t tmp = 0; tmp <= 5; tmp++)
        room.dir_option[tmp] = 0;

      room.ex_descriptions = {};
    }

    for (;;)
    {
      ch = fread_char(in); /* dir field */

      /* direction field */
      if (ch == 'D')
      {
        dir = fread_int(in, 0, 5);
        setup_dir(in, room_nr, dir);
      }
      /* extra description field */
      else if (ch == 'E')
      {
        // strip off the \n after the E
        if (fread_char(in) != '\n')
        {
          dc_fseek(in, -1, SEEK_CUR);
        }

        auto keyword = fread_string(in, 0);
        auto description = fread_string(in, 0);

        if (room_nr)
        {
          room.ex_descriptions[keyword] = description;
        }
      }
      else if (ch == 'B')
      {
        deny_data *deni;

        deni = new deny_data;
        deni->vnum = fread_int(in, -1, 2147483467);

        if (room_nr)
        {
          deni->next = room.denied;
          room.denied = deni;
        }
        else
        {
          delete deni;
        }
      }
      else if (ch == 'S') /* end of current room */
        break;
      else if (ch == 'C')
      {
        int c_class = fread_int(in, 0, CLASS_MAX);
        if (room_nr)
        {
          room.allow_class[c_class] = true;
        }
      }
    } // of for (;;) (get directions and extra descs)
  } // if == $

  return in;
}

struct VNUM_Range
{
  vnum_t first{};
  vnum_t last{};
};
struct VNUM_Range &operator<<(struct VNUM_Range &vnum_range, const QString &filename);
