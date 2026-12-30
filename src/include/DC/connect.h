#pragma once
#include <qbytearray.h>
#include <qhostaddress.h>
#include <qjsonobject.h>
#include <qjsonvalue.h>
#include <qhash.h>
#include <qmap.h>
#include <qlist.h>
#include <qmap.h>
#include <qstring.h>
#include <qtypes.h>
#include <stdint.h>
#include <time.h>
#include <array>
#include <optional>
#include <queue>

/************************************************************************
| $Id: connect.h,v 1.14 2011/08/28 18:29:45 jhhudso Exp $
| connect.h
| Description: State of connectedness information.
*/
#include "DC/newedit.h"
#include "DC/character.h"
#include "DC/comm.h"
#include "DC/common.h"

class Character;
enum class attribute_t : uint_fast8_t;
enum class inet_protocol_family_t;

int isbanned(QHostAddress address);

#define STATE(d) ((d)->connected)

// if you change, make sure you update char *connected_states[] in const.C
// also update connected_types[]

#define MAX_RAW_INPUT_LENGTH 512

class stat_data
{
public:
  stat_data();
  void setMin(void);
  uint8_t getMin(uint8_t cur, int8_t mod, uint8_t min);
  int str[5], tel[5], wis[5], dex[5], con[5];
  int min_str, min_int, min_wis, min_dex, min_con;
  quint64 points;
  attribute_t selection{};
  uint8_t race;
  uint8_t clss;
  bool increase(quint64 points = 1);
  bool decrease(quint64 points = 1);
};

class Proxy
{
public:
  Proxy(QString);
  Proxy(void) {}

  inet_protocol_family_t getInet_Protocol_Fanily(void) { return inet_protocol_family; }
  QString getHeader(void) { return header; }
  bool isActive(void) { return active; }
  QHostAddress getSourceAddress(void) { return source_address; }
  QHostAddress getDestinationAddress(void) { return destination_address; }
  quint16 getSourcePort(void) { return source_port; }
  quint16 getDestinationPort(void) { return destination_port; }

private:
  inet_protocol_family_t inet_protocol_family = {};
  QString header = {};
  bool active = false;
  QHostAddress source_address = {};
  QHostAddress destination_address = {};
  quint16 source_port = {};
  quint16 destination_port = {};
};

class Descriptor
{
public:
  enum Type
  {
    telnet,
    ssh
  };

  Descriptor(int fd = 0, Type type = Type::telnet) : fd_(fd), type_(type) {}
  bool operator==(int fd) { return fd_ == fd; }
  bool operator==(unsigned int fd) { return fd_ == fd; }
  bool operator<(int fd) { return fd_ < fd; }
  bool operator>(int fd) { return fd_ > fd; }
  operator int() const { return fd_; }
  operator QString() const { return QString::number(fd_); }

private:
  qintptr fd_;
  Type type_;
};

class Connection
{
public:
  enum states
  {
    PLAYING,
    GET_PROXY,
    GET_NAME,
    GET_OLD_PASSWORD,
    CONFIRM_NEW_NAME,
    GET_NEW_PASSWORD,
    CONFIRM_NEW_PASSWORD,
    GET_NEW_SEX,
    OLD_GET_CLASS,
    READ_MOTD,
    SELECT_MENU,
    RESET_PASSWORD,
    CONFIRM_RESET_PASSWORD,
    EXDSCR,
    OLD_GET_RACE,
    WRITE_BOARD,
    EDITING,
    EDITING_V2,
    SEND_MAIL,
    DELETE_CHAR,
    OLD_CHOOSE_STATS,
    PFILE_WIPE,
    ARCHIVE_CHAR,
    CLOSE,
    CONFIRM_PASSWORD_CHANGE,
    EDIT_MPROG,
    DISPLAY_ENTRANCE,
    PRE_DISPLAY_ENTRANCE,
    SELECT_RECOVERY_MENU,
    GET_NEW_RECOVERY_QUESTION,
    GET_NEW_RECOVERY_ANSWER,
    GET_NEW_RECOVERY_EMAIL,
    QUESTION_ANSI,
    GET_ANSI,
    QUESTION_SEX,
    QUESTION_STAT_METHOD,
    GET_STAT_METHOD,
    OLD_STAT_METHOD,
    NEW_STAT_METHOD,
    NEW_PLAYER,
    QUESTION_RACE,
    GET_RACE,
    QUESTION_CLASS,
    GET_CLASS,
    QUESTION_STATS,
    GET_STATS
  };
  Q_ENUM(states)

  Proxy proxy = {};
  Descriptor descriptor = {};
  states connected = {};
  states web_connected = {};
  quint64 wait = {}; /* wait before processing additional commands */

  char *showstr_head = {}; /* for paging through texts	*/
  const char **showstr_vector = {};
  int showstr_count = {};
  int showstr_page = {};

  QString *hashstr = {};
  QByteArray output = {}; /* output buffer for writing to connection	*/
  QByteArray inbuf = {};
  std::queue<QByteArray> input = {};    /* queue of unprocessed input	*/
  CharacterPtr character = {};          /* linked to char		*/
  CharacterPtr original_character = {}; /* for switch / return		*/
  class Connection *snooping = {};      /* Who is this char snooping       */
  class Connection *snoop_by = {};      /* And who is snooping this char   */
  class Connection *next = {};          /* link to next descriptor	*/
  int tick_wait = {};                   /* # ticks desired to wait	*/
  int reallythere = {};                 /* Goddamm #&@$*% sig 13 (hack) */
  int prompt_mode = {};
  uint8_t idle_tics = {};
  time_t login_time = {};
  stat_data *stats = {}; // for rolling up a char

  QString *strnew = {}; /* for the modify-str system	*/
  QString backstr = {};
  int idle_time = {}; // How long the descriptor has been idle, overall.
  bool color = {};
  bool server_size_echo = false;
  bool allowColor = 1;
  bool gmcp = false;
  QString gmcp_client = {};
  QString gmcp_client_version = {};
  QStringList gmcp_supports = {};

  static constexpr char TELNET_OPTION_GMCP = '\xC9';
  static constexpr qsizetype MAX_SUBNEGOTIATION_LENGTH = 4096;
  static constexpr qsizetype MAX_GMCP_ITEMS = 250;

  void send(QString txt);
  QByteArray parseTelnet(const QByteArray &raw);
  bool supportsGMCP(QString package) const;
  void sendGMCP(QString package, QJsonObject data = {});
  void updateGMCP(void);
  void sendGMCPValue(QString package, const QJsonValue &data);
  void sendGMCPWrongDir(int direction);

  QHostAddress getPeerAddress(void)
  {
    return peer_address_;
  }
  QHostAddress getPeerOriginalAddress(void)
  {
    if (proxy.isActive())
    {
      return proxy.getSourceAddress();
    }
    return getPeerAddress();
  }

  QString getPeerFullAddressString(void)
  {
    if (proxy.isActive())
    {
      return QStringLiteral("%1 via %2").arg(getPeerOriginalAddress().toString()).arg(getPeerAddress().toString());
    }
    else
    {
      return getPeerOriginalAddress().toString();
    }
  }

  void setPeerAddress(QHostAddress address)
  {
    peer_address_ = address;
  }

  void setPeerPort(uint16_t port)
  {
    peer_port_ = port;
  }

  QString getName(void);
  inline bool isEditing(void) const noexcept
  {
    return connected == Connection::states::EDITING ||
           connected == Connection::states::EDITING_V2 ||
           connected == Connection::states::WRITE_BOARD ||
           connected == Connection::states::EDIT_MPROG ||
           connected == Connection::states::SEND_MAIL ||
           connected == Connection::states::EXDSCR;
  }
  inline bool isPlaying(void) const noexcept
  {
    return connected == Connection::states::PLAYING;
  }
  int process_output(void);
  QString createBlackjackPrompt(void);
  QString createPrompt(void);
  void setOutput(QString output_buffer);
  void appendOutput(QString output_buffer);
  QByteArray getOutput(void) const;
  void editor_parse_line(QString str);
  void parse_action(parse_t action, QString str);
  void write_to_output(QString txt);

private:
  enum class telnet_state_t
  {
    Data,
    Command,
    Option,
    Subnegotiation,
    SubnegotiationCommand
  };

  void handleTelnetOption(char verb, char option);
  void handleGMCP(const QByteArray &message);
  void resetGMCP(void);
  void updateGMCPCached(const QString &package, const QJsonValue &data);
  void updateGMCPVitals(void);
  void updateGMCPRoom(void);
  void updateGMCPCharacter(void);
  void updateGMCPItems(void);
  void updateGMCPRoomPlayers(void);
  void updateGMCPGroup(void);
  QMap<QString, QMap<QString, qint64>> gmcpSkills(void) const;
  void sendGMCPSkills(const QJsonObject &request);

  QHostAddress peer_address_ = {};
  uint16_t peer_port_ = {};
  telnet_state_t telnet_state_ = telnet_state_t::Data;
  char telnet_verb_ = {};
  QByteArray subnegotiation_ = {};
  std::optional<std::array<qint64, 8>> gmcp_vitals_ = {};
  std::optional<std::array<qint64, 3>> gmcp_room_ = {};
  QHash<QString, QJsonValue> gmcp_sent_ = {};
  quint64 gmcp_pass_ = {};
  std::optional<size_t> gmcp_inventory_ = {};
  std::optional<size_t> gmcp_room_items_ = {};
  std::optional<QMap<QString, QString>> gmcp_room_players_ = {};
  qint64 gmcp_room_players_room_ = {};
};

class Sockets
{
public:
  Sockets(CharacterPtr ch = nullptr, QString searchkey = "");
  QMap<QString, quint64> getIPs(void) const { return IPs_; }
  QList<Connection *> getConnections(void) const { return connections_; }
  quint64 getLongestNameSize(void) const { return longest_name_size_; }
  quint64 getLongestIPSize(void) const { return longest_IP_size_; }
  quint64 getLongestConnectionStateSize(void) const { return longest_connection_state_size_; }
  quint64 getLongestIdleSize(void) const { return longest_idle_size_; }

private:
  QMap<QString, quint64> IPs_{};
  QList<Connection *> connections_{};
  qsizetype longest_name_size_{};
  qsizetype longest_IP_size_{};
  qsizetype longest_connection_state_size_{};
  qsizetype longest_idle_size_{};
};
