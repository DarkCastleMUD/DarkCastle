#pragma once
/***************************************************************************
| comm.h: New comm stuff to make the rewrite of comm.C work properly
*/

#include <qcontainerfwd.h>
#include <qlist.h>
#include <qstring.h>
#include <qtypes.h>
#include <stdint.h>
#include <string>
#include <QStringList>

#include "DC/connect.h"
#include "DC/terminal.h"

typedef int socket_t;

#define SEND_TO_Q(messg, desc) write_to_output((messg), desc)
#define CLOSE_SOCKET(sock) close(sock)
#define SMALL_BUFSIZE 1024
#define LARGE_BUFSIZE (24 * 2048)
#define GARBAGE_SPACE 32
#define NUM_RESERVED_DESCS 8
#define HOST_LENGTH 30

enum pulse_type
{
  TIMER,
  MOBILE,
  OBJECT,
  VIOLENCE,
  BARD,
  TENSEC,
  WEATHER,
  TIME,
  REGEN,
  SHORT
};

class pulse_info
{
public:
  pulse_type pulse;
  quint64 duration;
  char name[];
};

const QStringList cond_colorcodes = {
    QStringLiteral(BOLD GREEN),
    QStringLiteral(GREEN),
    QStringLiteral(BOLD YELLOW),
    QStringLiteral(YELLOW),
    QStringLiteral(RED),
    QStringLiteral(BOLD RED),
    QStringLiteral(BOLD GREY)};

#define BAN_NOT 0
#define BAN_NEW 1
#define BAN_SELECT 2
#define BAN_ALL 3

#include "DC/character.h"

class Character;
class Connection;
class QByteArray;
class Descriptor;

void write_to_output(const char *txt, class Connection *t);
void write_to_output(QByteArray txt, class Connection *d);
void write_to_output(std::string txt, class Connection *d);
void write_to_output(QString txt, class Connection *t);
ssize_t write_to_descriptor(Descriptor desc, QByteArray txt);
QByteArray makePrintable(QByteArray input);
void scramble_text(char *txt);
QString scramble_text(QString txt);
void warn_if_duplicate_ip(CharacterPtr ch);
void record_msg(QString messg, CharacterPtr ch);
void send_info(QString messg);
void send_info(std::string messg);
void send_info(const char *messg);
bool is_multi(CharacterPtr ch);
void telnet_ga(Connection *d);
void telnet_sga(Connection *d);
void telnet_gmcp(Connection *d);
void gmcp_channel(Character *to, const QString &channel, Character *talker, const QString &text);
void telnet_echo_off(class Connection *d);
void telnet_echo_on(class Connection *d);
void update_bard_singing(void);
void affect_update(int32_t duration_type); /* In spells.c */
const char *calc_color(int hit, int max_hit);
const char *calc_color_align(int align);
char *calc_condition(CharacterPtr ch, bool colour = false);
CharacterPtr get_charmie(CharacterPtr ch);
