/*
************************************************************************
*   File: comm.c                                        Part of CircleMUD *
*  Usage: Communication, socket handling, main(), central game loop       *
*                                                                         *
*  All rights reserved.  See license.doc for complete information.        *
*                                                                         *
*  Copyright (C) 1993, 94 by the Trustees of the Johns Hopkins University *
*  CircleMUD is based on DikuMUD, Copyright (C) 1990, 1991.               *
************************************************************************ */
#include <unistd.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <sys/resource.h>
#include <netinet/in.h>
#include <arpa/telnet.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/types.h>
#include <signal.h>
#include <sys/time.h>
#include <qcompare.h>
#include <qobjectdefs.h>
#include <assert.h>
#include <qbytearray.h>
#include <qchar.h>
#include <qcontainerfwd.h>
#include <qelapsedtimer.h>
#include <qfile.h>
#include <qfuture.h>
#include <qhostaddress.h>
#include <qhttpserverrequest.h>
#include <qhttpserverresponse.h>
#include <qjsonarray.h>
#include <qjsondocument.h>
#include <qjsonobject.h>
#include <qlist.h>
#include <qlocale.h>
#include <qlogging.h>
#include <qloggingcategory.h>
#include <qminmax.h>
#include <qqueue.h>
#include <qstring.h>
#include <qswap.h>
#include <qtconcurrentrun.h>
#include <qtcpserver.h>
#include <qtextstream.h>
#include <qtypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/select.h>
#include <cerrno>
#include <cstring>
#include <ctime>
#include <cctype>
#include <initializer_list>
#include <map>
#ifdef TRACY_ENABLE
#include <tracy/Tracy.hpp>
#endif
#include <sstream>
#include <iostream>
#include <list>
#include <algorithm>
#include <string>
#include <queue>
#include <cstdint>
#include <QTimer>
#include <QHttpServer>
#include <QMap>

#include "DC/terminal.h"
#include "DC/act.h"
#include "DC/room.h"
#include "DC/structs.h"
#include "DC/connect.h"
#include "DC/interp.h"
#include "DC/handler.h"
#include "DC/db.h"
#include "DC/comm.h"
#include "DC/returnvals.h"
#include "DC/quest.h"
#include "DC/shop.h"
#include "DC/Leaderboard.h"
#include "DC/Timer.h"
#include "DC/Index.h"
#include "DC/Trace.h"
#include "DC/affect.h"
#include "DC/common.h"
#include "DC/dcstdio.h"
#include "DC/levels.h"
#include "DC/mobile.h"
#include "DC/timeinfo.h"
#ifdef USE_SQL
#include "Backend/Database.h"
#endif
#include "DC/obj.h"
#include "DC/DC.h"
#include "DC/CommandStack.h"
#include "DC/SSH.h"
#include "DC/character.h"
#include "DC/memory.h"
#include "DC/sustain.h"
#include "DC/class.h"
#include "DC/player.h"
#include "DC/race.h"
#include "DC/spells.h"
#include "DC/utility.h"

class multiplayer
{
public:
  QHostAddress host;
  QString name1;
  QString name2;
};

#ifndef INVALID_SOCKET
#define INVALID_SOCKET -1
#endif

extern bool MOBtrigger;

// This is turned on right before we call game_loop
int do_not_save_corpses = 1;
int try_to_hotboot_on_crash = 0;
int was_hotboot = 0;
int died_from_sigsegv = 0;

/* these are here for the eventual addition of ban */
int num_invalid = 0;
int restrict = 0;

/* externs */
extern int restrict;
// extern int mini_mud;
// extern int no_rent_check;

/* In db.c */
extern const char *sector_types[];
extern char *sky_look[];

void check_champion_and_website_who_list(void);
void save_slot_machines(void);
void check_silence_beacons(void);

/* local globals */
txt_block *bufpool = 0; /* pool of large output buffers */
int buf_largecount = 0; /* # of large buffers which exist */
int buf_overflows = 0;  /* # of overflows of output */
int buf_switches = 0;   /* # of switches from small to large buf */
int _shutdown = 0;      /* clean shutdown */
// int nameserver_is_slow = 0;	/* see config.c */
// extern int auto_save;		/* see config.c */
// extern int autosave_time;	/* see config.c */
struct timeval null_time; /* zero-valued time structure */
time_t start_time;

// heartbeat globals
int pulse_timer;
int pulse_mobile;
int pulse_bard;
int pulse_violence;
int pulse_tensec;
int pulse_weather;
int pulse_regen;
int pulse_time;
int pulse_short; // short timer, for archery

#ifdef USE_SQL
Database db;
#endif

/* functions in this file */
void short_activity();
void skip_spaces(char **string);
char *any_one_arg(char *argument, char *first_arg);
const char *calc_color(int hit, int max_hit);
QByteArray get_from_q(std::queue<QByteArray> &input_queue);
void signal_setup(void);
int new_descriptor(int s);
int process_input(class Connection *t);
void flush_queues(class Connection *d);
int perform_subst(class Connection *t, char *orig, char *subst);

void check_idle_passwords(void);
void init_heartbeat();
void heartbeat();
void report_debug_logging();

/* extern fcnts */
void pulse_takeover(void);
void point_update(void); /* In limits.c */
void food_update(void);  /* In limits.c */
void object_activity(quint64 pulse_type);
void update_corpses_and_portals(void);
void string_hash_add(class Connection *d, QString str);
void time_update();
void weather_update();
void send_hint();
extern void pulse_command_lag();

// extern char greetings1[MAX_STRING_LENGTH];
// extern char greetings2[MAX_STRING_LENGTH];
// extern char greetings3[MAX_STRING_LENGTH];
// extern char greetings4[MAX_STRING_LENGTH];

enum telnet : char
{
  se = '\xF0',
  sb = '\xFA',
  will_opt = '\xFB',
  wont_opt = '\xFC',
  do_opt = '\xFD',
  dont_opt = '\xFE',
  iac = '\xFF'
};

const QByteArray telnet_will_gmcp = QByteArray().append(telnet::iac).append(telnet::will_opt).append(Connection::TELNET_OPTION_GMCP);
const QByteArray telnet_wont_gmcp = QByteArray().append(telnet::iac).append(telnet::wont_opt).append(Connection::TELNET_OPTION_GMCP);
const QByteArray telnet_gmcp_begin = QByteArray().append(telnet::iac).append(telnet::sb).append(Connection::TELNET_OPTION_GMCP);
const QByteArray telnet_gmcp_end = QByteArray().append(telnet::iac).append(telnet::se);

// writes all the descriptors to file so we can open them back up after
// a reboot
int DC::write_hotboot_file(void)
{
  class Connection *sd;

  {
    auto fp = dc_fopen("hotboot", "w");
    if (!fp)
    {
      logentry(QStringLiteral("Hotboot failed, unable to open hotboot file."), 0, DC::LogChannel::LOG_MISC);
      return 0;
    }
    // for_each(dc.telnet_server_descriptor_list.begin(), dc.telnet_server_descriptor_list.end(), [fp](server_descriptor_list_i i)
    for_each(telnet_server_descriptor_list.begin(), telnet_server_descriptor_list.end(), [&fp](const int &fd)
             { dc_fprintf(fp, "%d\n", fd); });

    for (Connection *d = descriptor_list; d; d = sd)
    {
      sd = d->next;
      if (!d->character || d->character->getLevel() < 1)
      {
        // Kick out anyone not currently playing in the game.
        write_to_descriptor(d->descriptor, "We are rebooting, come back in a minute.");
        close_socket(d);
      }
      else
      {
        STATE(d) = Connection::states::PLAYING; // if editors.
        if (d->original_character)
        {
          dc_fprintf(fp, "%d\n%s\n%s\n", d->descriptor, GET_NAME(d->original_character), qPrintable(d->getPeerOriginalAddress().toString()));
          if (d->original_character->player)
          {
            d->original_character->player->last_site = d->original_character->desc->getPeerOriginalAddress().toString();
            d->original_character->player->time.logon = time(0);
          }
          d->original_character->save_char_obj();
        }
        else
        {
          dc_fprintf(fp, "%d\n%s\n%s\n", d->descriptor, GET_NAME(d->character), qPrintable(d->getPeerOriginalAddress().toString()));
          if (d->character->player)
          {
            d->character->player->last_site = d->character->desc->getPeerOriginalAddress().toString();
            d->character->player->time.logon = time(0);
          }
          d->character->save_char_obj();
        }
        if (d->gmcp)
        {
          write_to_descriptor(d->descriptor, telnet_wont_gmcp);
          d->gmcp = false;
        }
        write_to_descriptor(d->descriptor, "Attempting to maintain your link during reboot.\nPlease wait..");
      }
    }

    logentry(QStringLiteral("Hotboot descriptor file successfully written."), 0, DC::LogChannel::LOG_MISC);

    chdir("../bin/");

    char *cwd = get_current_dir_name();
    if (cwd != nullptr)
    {
      logentry(QStringLiteral("Hotbooting %1 at [%2]").arg(DC::getInstance()->applicationFilePath()).arg(cwd), 108, DC::LogChannel::LOG_GOD);
      free(cwd);
    }

    ssh.close();
  }

  if (execv(qPrintable(applicationFilePath()), cf.argv_) == -1)
  {
    char execv_strerror[1024] = {};
    strerror_r(errno, execv_strerror, sizeof(execv_strerror));

    logentry(QStringLiteral("Hotboot execv(%1, argv) failed with error: %2").arg(applicationFilePath()).arg(execv_strerror), 0, DC::LogChannel::LOG_MISC);

    // wipe the file since we can't use it anyway
    if (unlink("hotboot") == -1)
    {
      char unlink_strerror[1024] = {};
      strerror_r(errno, unlink_strerror, sizeof(unlink_strerror));

      logentry(QStringLiteral("Hotboot unlink(\"hotboot\") failed with error: %1").arg(unlink_strerror), 0, DC::LogChannel::LOG_MISC);
    }

    for (Connection *d = descriptor_list; d; d = d->next)
    {
      write_to_descriptor(d->descriptor, telnet_will_gmcp);
    }

    chdir(qPrintable(cf.library_directory));
    return 0;
  }

  return 1;
}

// attempts to read in the descs written to file, and reconnect their
// links to the mud.
int DC::load_hotboot_descs(void)
{
  QFile hotboot_file{QStringLiteral("hotboot")};
  if (!hotboot_file.exists())
  {
    return {};
  }

  if (hotboot_file.open(QFile::ReadOnly))
  {
    unlink("hotboot");
    logmisc(QStringLiteral("Hotboot, reloading characters."));

    QTextStream out(&hotboot_file);
    std::for_each(cf.telnet_ports.begin(), cf.telnet_ports.end(), [this, &out](in_port_t &port)
                  {
             int fd;
            out >> fd;
            //qDebug("Read %d for port %d", fd, port);
            telnet_server_descriptor_list.insert(fd); });

    while (!out.atEnd())
    {
      int descriptor;
      out >> descriptor;
      if (out.atEnd())
        break;
      QString character_name;
      out >> character_name;
      if (out.atEnd())
        break;
      QString address;
      out >> address;
      if (out.atEnd())
        break;
      // qDebug("Read %d as descriptor for character '%s' from %s", descriptor, qPrintable(character_name), qPrintable(address));

      auto d = new Connection;
      d->idle_time = 0;
      d->idle_tics = 0;
      d->wait = 1;
      d->prompt_mode = 1;
      d->output = {};
      d->input = std::queue<QByteArray>();
      d->output = character_name.toUtf8(); // store it for later
      d->login_time = time(0);
      d->setPeerAddress(QHostAddress(address));
      d->descriptor = descriptor;
      write_to_descriptor(descriptor, telnet_will_gmcp);

      for (const auto &str : {"Recovering...\n", "Link recovery successful.\nPlease wait while mud finishes rebooting...\n"})
      {
        if (write_to_descriptor(descriptor, str) == -1)
        {
          logentry(QStringLiteral("Address: %1 Character: %2 Descriptor: %3 failed to recover from hotboot.").arg(address).arg(character_name).arg(descriptor));
          CLOSE_SOCKET(descriptor);
          delete d;
          d = {};
          break;
        }
      }
      if (!d)
        continue;

      d->next = DC::getInstance()->descriptor_list;
      DC::getInstance()->descriptor_list = d;
    }
    hotboot_file.close();
  }

  unlink("hotboot"); // if the above unlink failed somehow(?),
                     // remove the hotboot file so that it dosen't think
                     // next reboot is another hotboot
  logentry(QStringLiteral("Successful hotboot file read."), 0, DC::LogChannel::LOG_MISC);
  return 1;
}

vnum_t DC::getObjectVNUM(ObjectPtr obj, bool *ok)
{
  if (obj)
  {
    if (ok)
    {
      *ok = true;
    }
    return obj->vnum_;
  }

  if (ok)
  {
    *ok = false;
  }
  return INVALID_VNUM;
}

void DC::finish_hotboot(void)
{
  class Connection *d;
  char buf[MAX_STRING_LENGTH];

  for (d = DC::getInstance()->descriptor_list; d; d = d->next)
  {
    write_to_descriptor(d->descriptor, "Reconnecting your link to your character...\n");

    if (!load_char_obj(d, d->output))
    {
      logmisc(QStringLiteral("Could not load char '%1' in hotboot.").arg(d->output));
      write_to_descriptor(d->descriptor, "Link Failed!  Tell an Immortal when you can.\n");
      close_socket(d);
      continue;
    }

    write_to_descriptor(d->descriptor, "Success...May your visit continue to suck...\n");

    d->output.clear();

    auto &character_list = DC::getInstance()->character_list;
    character_list.insert(d->character);

    d->character->do_on_login_stuff();

    STATE(d) = Connection::states::PLAYING;

    update_max_who();
  }

  for (d = DC::getInstance()->descriptor_list; d; d = d->next)
  {
    do_look(d->character, "");
    d->character->save(cmd_t::SAVE_SILENTLY);
  }
}

/* Init sockets, run game, and cleanup sockets */
void DC::init_game(void)
{

  dc_fopen("died_in_bootup", "w");

  logverbose(QStringLiteral("Attempting to load hotboot file."));

  if (load_hotboot_descs())
  {
    logverbose(QStringLiteral("Hotboot Loading complete."));
    was_hotboot = 1;
  }
  else
  {
    logverbose(QStringLiteral("Hotboot failed.  Starting regular sockets."));
    logverbose(QStringLiteral("Opening mother connections."));

    std::for_each(cf.telnet_ports.begin(), cf.telnet_ports.end(), [this](in_port_t &port)
                  {
               logf(0, DC::LogChannel::LOG_MISC, "Opening telnet port %d.", port);
               auto listen_fd = init_socket(port);
               if (listen_fd >= 0)
               {
                 telnet_server_descriptor_list.insert(listen_fd);
               }
               else
               {
                 logf(0, DC::LogChannel::LOG_MISC, "Error opening telnet port %d.", port);
               } });

    std::for_each(cf.ssh_ports.begin(), cf.ssh_ports.end(), [this](in_port_t &port)
                  {
               logf(0, DC::LogChannel::LOG_MISC, "Opening SSH port %d.", port);
               auto listen_fd = init_socket(port);
               if (listen_fd >= 0)
               {
                 ssh_server_descriptor_list.insert(listen_fd);
               }
               else
               {
                 logf(0, DC::LogChannel::LOG_MISC, "Error opening SSH port %d.", port);
               } });
  }

  start_time = time(0);
  boot_db();

  if (was_hotboot)
  {
    logentry(QStringLiteral("Connecting hotboot characters to their descriptiors"), 0, DC::LogChannel::LOG_MISC);
    finish_hotboot();
  }

  logverbose(QStringLiteral("Signal trapping."));
  signal_setup();

  // we got all the way through, let's turn auto-hotboot back on
  try_to_hotboot_on_crash = 1;

  logentry(QStringLiteral("Entering game loop."), 0, DC::LogChannel::LOG_MISC);

  unlink("died_in_bootup");

  if (DC::getInstance()->cf.bport == false)
  {
    do_not_save_corpses = 0;
  }

  if (cf.testing)
  {
    game_test_init();
  }
  else
  {
    game_loop_init();
  }

  do_not_save_corpses = 1;

  logentry(QStringLiteral("Closing all sockets."), 0, DC::LogChannel::LOG_MISC);
  while (DC::getInstance()->descriptor_list)
  {
    close_socket(DC::getInstance()->descriptor_list);
  }

  for_each(telnet_server_descriptor_list.begin(), telnet_server_descriptor_list.end(), [](const int &fd)
           {
             logf(0, DC::LogChannel::LOG_MISC, "Closing fd %d.", fd);
             CLOSE_SOCKET(fd); });

  logentry(QStringLiteral("Goodbye."), 0, DC::LogChannel::LOG_MISC);
  logentry(QStringLiteral("Normal termination of game."), 0, DC::LogChannel::LOG_MISC);
}

/*
 * init_socket sets up the mother descriptor - creates the socket, sets
 * its options up, binds it, and listens.
 */
int DC::init_socket(in_port_t port)
{
  int fd, opt;
  struct sockaddr_in sa;

  if ((fd = socket(AF_INET, SOCK_STREAM, 0)) < 0)
  {
    perror("Error creating socket");
    exit(1);
  }

  opt = LARGE_BUFSIZE + GARBAGE_SPACE;
  if (setsockopt(fd, SOL_SOCKET, SO_SNDBUF, (char *)&opt, sizeof(opt)) < 0)
  {
    perror("setsockopt SNDBUF");
    exit(1);
  }

  opt = 1;
  if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, (char *)&opt, sizeof(opt)) < 0)
  {
    perror("setsockopt REUSEADDR");
    exit(1);
  }

  struct linger ld;
  ld.l_onoff = 0;
  ld.l_linger = 0;
  if (setsockopt(fd, SOL_SOCKET, SO_LINGER, (char *)&ld, sizeof(ld)) < 0)
  {
    perror("setsockopt LINGER");
    exit(1);
  }

  sa.sin_family = AF_INET;
  sa.sin_port = htons(port);
  sa.sin_addr.s_addr = htonl(INADDR_ANY);

  if (bind(fd, (struct sockaddr *)&sa, sizeof(sa)) < 0)
  {
    perror("bind");
    CLOSE_SOCKET(fd);
    exit(1);
  }

  if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
  {
    perror("init_socket : fcntl : nonblock");
    exit(1);
  }

  if (listen(fd, 5) < 0)
  {
    perror("init_socket : listen");
    exit(1);
  }
  return fd;
}

// This is set as a global...it is the increment variable for the descriptor list
// used in game_loop.  It has to be global so that "close_socket" can increment
// it if we are closing the socket that is next to be processed.
class Connection *next_d;
std::stringstream timingDebugStr;
quint64 pulseavg = 0;

/*
 * game_loop contains the main loop which drives the entire MUD.  It
 * cycles once every 0.10 seconds and is responsible for accepting new
 * new connections, polling existing connections for input, dequeueing
 * output and sending it out to players, and calling "heartbeat" function
 */

void DC::game_loop(void)
{
  static QElapsedTimer last_execution;
  if (last_execution.isValid())
  {
    quint64 nsecs_expired = last_execution.nsecsElapsed();
    double msecs_expired = 0;
    if (nsecs_expired >= 1000000)
    {
      msecs_expired = nsecs_expired / 1000000.0;
      // qDebug() << QStringLiteral("%1 msec.").arg(msecs_expired);
    }
    else
    {
      // qDebug() << QStringLiteral("%1 nsec.").arg(nsecs_expired);
    }

    last_execution.restart();
  }
  else
  {
    last_execution.start();
  }

  QString comm = {};
  char buf[128] = {};
  class Connection *d = {};
  int telnet_maxdesc = {};
  int ssh_maxdesc = {};
  int aliased = false;

  /* The Main Loop.  The Big Cheese.  The Top Dog.  The Head Honcho.  The.. */
  PerfTimers["gameloop"].start();
  // Set CommandStack to track a command stack with max queue depth of 20
  CommandStack cstack(0, 5);

  selfpurge = false;
  // Set up the input, output, and exception sets for select().
  FD_ZERO(&telnet_readfds);
  FD_ZERO(&telnet_writefds);
  FD_ZERO(&telnet_exceptfds);
  FD_ZERO(&ssh_readfds);
  FD_ZERO(&ssh_writefds);
  FD_ZERO(&ssh_exceptfds);

  for_each(telnet_server_descriptor_list.begin(), telnet_server_descriptor_list.end(), [&](const int &fd)
           {
               FD_SET(fd, &telnet_readfds);
               if (fd > telnet_maxdesc)
               {
                 telnet_maxdesc = fd;
               } });

  for (d = descriptor_list; d; d = d->next)
  {
    if (d->descriptor > telnet_maxdesc)
      telnet_maxdesc = d->descriptor;
    FD_SET(d->descriptor, &telnet_readfds);
    FD_SET(d->descriptor, &telnet_writefds);
    FD_SET(d->descriptor, &telnet_exceptfds);
  }

  // poll (without blocking) for new input, output, and exceptions
  if (select(telnet_maxdesc + 1, &telnet_readfds, &telnet_writefds, &telnet_exceptfds, &null_time) < 0)
  {
    int save_errno = errno;
    perror("game_loop : select : poll");
    if (save_errno != EINTR)
    {
      return;
    }
  }

  // If new connection waiting, accept it
  for_each(telnet_server_descriptor_list.begin(), telnet_server_descriptor_list.end(), [&](const int &fd)
           {
               if (FD_ISSET(fd, &telnet_readfds))
               {
                 new_descriptor(fd);
               } });

  // close the weird descriptors in the exception set
  for (d = descriptor_list; d; d = next_d)
  {
    next_d = d->next;
    if (FD_ISSET(d->descriptor, &telnet_exceptfds))
    {
      FD_CLR(d->descriptor, &telnet_readfds);
      FD_CLR(d->descriptor, &telnet_writefds);
      close_socket(d);
    }
  }

  /* process descriptors with input pending */
  for (d = descriptor_list; d; d = next_d)
  {
    next_d = d->next;

    const auto idle_seconds = d->idle_time / DC::PASSES_PER_SEC;
    if (FD_ISSET(d->descriptor, &telnet_readfds))
    {
      if (process_input(d) < 0)
      {
        close_socket(d);
      }
    }
    else
    {
      switch (d->connected)
      {
      case Connection::states::GET_NAME:
      case Connection::states::GET_OLD_PASSWORD:
        if (idle_seconds > 30)
        {
          SEND_TO_Q(QStringLiteral("Disconnected for being idle for over 30 seconds.\n"), d);
          close_socket(d);
        }
        break;
      case Connection::PLAYING:
      case Connection::GET_PROXY:
      case Connection::CONFIRM_NEW_NAME:
      case Connection::GET_NEW_PASSWORD:
      case Connection::CONFIRM_NEW_PASSWORD:
      case Connection::GET_NEW_SEX:
      case Connection::OLD_GET_CLASS:
      case Connection::READ_MOTD:
      case Connection::SELECT_MENU:
      case Connection::RESET_PASSWORD:
      case Connection::CONFIRM_RESET_PASSWORD:
      case Connection::EXDSCR:
      case Connection::OLD_GET_RACE:
      case Connection::WRITE_BOARD:
      case Connection::EDITING:
      case Connection::EDITING_V2:
      case Connection::SEND_MAIL:
      case Connection::DELETE_CHAR:
      case Connection::OLD_CHOOSE_STATS:
      case Connection::PFILE_WIPE:
      case Connection::ARCHIVE_CHAR:
      case Connection::CLOSE:
      case Connection::CONFIRM_PASSWORD_CHANGE:
      case Connection::EDIT_MPROG:
      case Connection::DISPLAY_ENTRANCE:
      case Connection::PRE_DISPLAY_ENTRANCE:
      case Connection::SELECT_RECOVERY_MENU:
      case Connection::GET_NEW_RECOVERY_QUESTION:
      case Connection::GET_NEW_RECOVERY_ANSWER:
      case Connection::GET_NEW_RECOVERY_EMAIL:
      case Connection::QUESTION_ANSI:
      case Connection::GET_ANSI:
      case Connection::QUESTION_SEX:
      case Connection::QUESTION_STAT_METHOD:
      case Connection::GET_STAT_METHOD:
      case Connection::OLD_STAT_METHOD:
      case Connection::NEW_STAT_METHOD:
      case Connection::NEW_PLAYER:
      case Connection::QUESTION_RACE:
      case Connection::GET_RACE:
      case Connection::QUESTION_CLASS:
      case Connection::GET_CLASS:
      case Connection::QUESTION_STATS:
      case Connection::GET_STATS:
        break;
      }
    }
  }

  /* process commands we just read from process_input */
  for (d = descriptor_list; d; d = next_d)
  {
    if (d->character != nullptr)
    {
      QLocale::setDefault(QLocale(d->character->getSetting("locale", "en_US")));
    }

    next_d = d->next;
    d->wait = MAX(d->wait, 1);
    if (d->connected == Connection::states::CLOSE)
    {
      close_socket(d); // So they don't have to type a command.
      continue;
    }
    --(d->wait);
    if (STATE(d) == Connection::states::QUESTION_ANSI ||
        STATE(d) == Connection::states::QUESTION_SEX ||
        STATE(d) == Connection::states::QUESTION_STAT_METHOD ||
        STATE(d) == Connection::states::NEW_STAT_METHOD ||
        STATE(d) == Connection::states::OLD_STAT_METHOD ||
        STATE(d) == Connection::states::QUESTION_RACE ||
        STATE(d) == Connection::states::QUESTION_CLASS ||
        STATE(d) == Connection::states::QUESTION_STATS ||
        STATE(d) == Connection::states::NEW_PLAYER)
    {
      nanny(d);
    }
    else if ((d->wait <= 0) && !d->input.empty())
    {

      comm = get_from_q(d->input);
      /* reset the idle timer & pull char back from void if necessary */
      d->wait = 1;
      d->prompt_mode = 1;

      if (d->showstr_count) /* reading something w/ pager     */
        show_string(d, qPrintable(comm));
      //	else if (d->str)		/* writing boards, mail, etc.     */
      //	  string_add(d, comm);
      else if (d->strnew && STATE(d) == Connection::states::EXDSCR)
        d->editor_parse_line(comm);
      else if (d->hashstr)
        string_hash_add(d, comm);
      else if (d->strnew && (d->character->isNonPlayer() || !isSet(d->character->player->toggles, Player::PLR_EDITOR_WEB)))
        d->editor_parse_line(comm);
      else if (d->connected != Connection::states::PLAYING) /* in menus, etc. */
        nanny(d, comm);
      else
      {              /* else: we're playing normally */
        if (aliased) /* to prevent recursive aliases */
          d->prompt_mode = 0;
        else if (d && d->character && d->character->player)
        {
          comm = d->character->player->perform_alias(comm);
        }
        PerfTimers["command"].start();
        // Azrack's a chode.  Don't forget to check
        // ->snooping before you check snooping->char:P
        if (!comm.isEmpty() && comm[0] == '%' && d->snooping && d->snooping->character)
        {
          d->snooping->character->command_interpreter(comm.sliced(1));
        }
        else
        {
          d->character->command_interpreter(comm); /* send it to interpreter */
        }
        PerfTimers["command"].stop();

      } // else if input
    } // if input
    // the below two if-statements are used to allow the mud to detect and respond
    // to web-browsers attempting to connect to the game on port 80
    // this line processes a "get" or "post" if available.  Otherwise it prints the
    // entrance screen.  If a player has already entered their name, it processes
    // that too.
    else if (d->connected == Connection::states::DISPLAY_ENTRANCE)
      nanny(d, "");
    // this line allows the mud to skip this descriptor until next pulse
    else if (d->connected == Connection::states::PRE_DISPLAY_ENTRANCE)
      d->connected = Connection::states::DISPLAY_ENTRANCE;
    else
      d->idle_time++;
  } // for

  // do what needs to be done.  violence, repoping, regen, etc.
  PerfTimers["heartbeat"].start();
  heartbeat();
  PerfTimers["heartbeat"].stop();

#ifdef USE_SQL
  PerfTimers["db"].start();
  db.processqueue();
  PerfTimers["db"].stop();
#endif
  PerfTimers["output"].start();

  /* send queued output out to the operating system (ultimately to user) */
  for (d = DC::getInstance()->descriptor_list; d; d = next_d)
  {
    next_d = d->next;
    if (d->flushOutput() < 0)
    {
      close_socket(d);
      continue;
    }
    d->updateGMCP();
    if ((FD_ISSET(d->descriptor, &telnet_writefds) && !d->output.isEmpty()) || d->prompt_mode)
      if (d->process_output() < 0)
        close_socket(d);
    // else
    // d->prompt_mode = 1;
  }
  PerfTimers["output"].stop();
  // we're done with this pulse.  Now calculate the time until the next pulse and sleep until then
  // we want to pulse DC::PASSES_PER_SEC times a second (duh).  This is currently 4.

  gettimeofday(&now_time_, nullptr);

  // temp removing this since it's spamming the crap out of us
  // else logf(110, DC::LogChannel::LOG_BUG, "0 delay on pulse");
  gettimeofday(&last_time_, nullptr);
  PerfTimers["gameloop"].stop();
#ifdef TRACY_ENABLE
  FrameMark;
#endif
}

void DC::game_loop_init(void)
{
  null_time.tv_sec = 0;
  null_time.tv_usec = 0;
  init_heartbeat();

  gettimeofday(&last_time_, nullptr);

  QTimer *gameLoopTimer = new QTimer(this);
  connect(gameLoopTimer, &QTimer::timeout, this, &DC::game_loop);
  gameLoopTimer->start(1000 / DC::PASSES_PER_SEC);

  QHttpServer server(this);
  QStringList myData;
  auto dc = this;

  server.route("/myApi/<arg>", QHttpServerRequest::Method::Get,
               [&dc](int id, const QHttpServerRequest &request)
               {
                 return QHttpServerResponse(QStringLiteral("int:%1\n").arg(id));
               });
  server.route("/myApi/<arg>/<arg>", QHttpServerRequest::Method::Get,
               [&dc](QString str, QString str2, const QHttpServerRequest &request)
               {
                 return QHttpServerResponse(QStringLiteral("str:%1 str2:%2\n").arg(str).arg(str2));
               });

  server.route("/test", [&dc](const QHttpServerRequest &request)
               {
    if (!dc->authenticate(request))
    {
      return QHttpServerResponse(QStringLiteral("Failed to authenticate.\n"));
    }

    auto future = QtConcurrent::run([]() {});

    if (future.isValid())
    {
      // QJsonArray array = QJsonArray::fromStringList(myData);

      return QHttpServerResponse(QStringLiteral("Success.\n"));
    }
    else
    {
      return QHttpServerResponse("Failed.\n");
    } });

  server.route("/", [&dc](const QHttpServerRequest &request)
               {
    if (!dc->authenticate(request))
    {
      return QHttpServerResponse(QStringLiteral("Failed to authenticate.\n"));
    }

    auto future = QtConcurrent::run([]() {});

    if (future.isValid())
    {
      return QHttpServerResponse(QStringLiteral("Success.\n"));
    }
    else
    {
      return QHttpServerResponse("Failed.\n");
    } });

  server.route("/shutdown", QHttpServerRequest::Method::Get, [this, &dc](const QHttpServerRequest &request)
               {
                 if (!dc->authenticate(request, 110))
                 {
                   return QHttpServerResponse(QStringLiteral("Failed to authenticate.\n"));
                 }

                 auto future = QtConcurrent::run([]() {});

                 int do_not_save_corpses = 1;

                 QString buf = QStringLiteral("Hot reboot by %1.\n").arg("HTTP /shutdown/");
                 send_to_all(buf);
                 logentry(buf, ANGEL, DC::LogChannel::LOG_GOD);
                 logentry(QStringLiteral("Writing sockets to file for hotboot recovery."), 0, DC::LogChannel::LOG_MISC);

                 for (const auto &ch : dc->character_list)
                 {
                   if (ch->player && ch->isPlayer())
                   {
                     ch->save();
                   }
                 }

                 if (!write_hotboot_file())
                 {
                   logentry(QStringLiteral("Hotboot failed.  Closing all sockets."), 0, DC::LogChannel::LOG_MISC);
                   return QHttpServerResponse("Failed.\n");
                 }

                 return QHttpServerResponse("Rebooting.\n"); });

  QLoggingCategory::setFilterRules("qt.httpserver=true");

  auto tcpserver = new QTcpServer();
  if (!tcpserver->listen(QHostAddress::LocalHost, 6980))
  {
    logmisc(QStringLiteral("Unable to listen to port 6980."));
  }

  if (!server.bind(tcpserver))
  {
    logmisc(QStringLiteral("Unable to bind HTTP server."));
  }

  exec();

  ssh.close();
}

void DC::game_test_init(void)
{
  assert(remove_all_codes(QStringLiteral("$B")) == "$$B");
  assert(remove_non_color_codes(QStringLiteral("$B")) == "$B");
  assert(nocolor_strlen(QStringLiteral("$B")) == 0);
  assert(remove_all_codes(QStringLiteral("$B123$R")) == "$$B123$$R");
  assert(remove_non_color_codes(QStringLiteral("$B123$R")) == "$B123$R");
  assert(nocolor_strlen(QStringLiteral("$B123$R")) == 3);

  char arg[] = " start 1";
  char name[MAX_STRING_LENGTH] = {};
  half_chop(arg, arg, name);
  assert(!strcmp(arg, "start"));
  assert(!strcmp(name, "1"));

  auto d = new Connection;
  CharacterPtr ch = new Character(this);
  ch->setName(u"Debugimp"_s);
  ch->player = new Player;
  ch->setType(Character::Type::Player);

  ch->desc = d;
  ch->setLevel(110);
  d->descriptor = 1;
  d->character = ch;
  d->output = {};

  auto &character_list = DC::getInstance()->character_list;
  character_list.insert(d->character);

  d->character->do_on_login_stuff();

  STATE(d) = Connection::states::PLAYING;

  for (uint32_t i = 0; i < UINT32_MAX; ++i)
  {
    QString aff_name = get_skill_name(i);
  }

  update_max_who();

  do_restore(ch, "debugimp");

  do_stand(ch, "");
  d->process_output();

  char_to_room(ch, 3001);
  d->process_output();
  ch->do_toggle({"pager"}, cmd_t::DEFAULT);
  ch->do_toggle({"ansi"}, cmd_t::DEFAULT);
  ch->do_toggle({}, cmd_t::DEFAULT);
  ch->do_goto({"23"});
  do_score(ch, "");
  d->process_output();

  do_load(ch, "m 23");
  d->process_output();

  do_look(ch, "debugimp");
  d->process_output();

  ch->do_bestow({"debugimp", "load"});
  d->process_output();

  do_load(ch, "m 23");
  d->process_output();

  ch->do_test({"all"});
  d->process_output();

  std::cout << std::endl;
  std::cerr << std::endl;
  exit(EXIT_SUCCESS);
}

extern void pulse_hunts();
void init_heartbeat()
{
  pulse_mobile = DC::PULSE_MOBILE;
  pulse_timer = DC::PULSE_TIMER;
  pulse_bard = DC::PULSE_BARD;
  pulse_violence = DC::PULSE_VIOLENCE;
  pulse_tensec = DC::PULSE_TENSEC;
  pulse_weather = DC::PULSE_WEATHER;
  pulse_regen = DC::PULSE_REGEN;
  pulse_time = DC::PULSE_TIME;
  pulse_short = DC::PULSE_SHORT;
}

void DC::heartbeat(void)
{
  if (--pulse_mobile < 1)
  {
    pulse_mobile = DC::PULSE_MOBILE;

    PerfTimers["mobile"].start();
    mobile_activity();
    PerfTimers["mobile"].stop();
    // qDebug("%lus %6luμs", PerfTimers["mobile"].getDiff().tv_sec, PerfTimers["mobile"].getDiff().tv_usec);

    PerfTimers["object"].start();
    object_activity(DC::PULSE_MOBILE);
    PerfTimers["object"].stop();
  }
  if (--pulse_timer < 1)
  {
    pulse_timer = DC::PULSE_TIMER;
    check_timer();
    sustain_update();

    PerfTimers["affect"].start();
    affect_update(DC::PULSE_TIMER);
    PerfTimers["affect"].stop();
  }
  if (--pulse_short < 1)
  {
    pulse_short = DC::PULSE_SHORT;
    PerfTimers["short"].start();
    short_activity();
    PerfTimers["short"].stop();
    pulse_command_lag();
  }
  // TODO - need to eventually modify this so it works for casters too so I can delay certain
  if (--pulse_bard < 1)
  {
    pulse_bard = DC::PULSE_BARD;

    PerfTimers["bard"].start();
    update_bard_singing();
    PerfTimers["bard"].stop();

    PerfTimers["mprogthrows"].start();
    update_mprog_throws(); // convienant place to put it
    PerfTimers["mprogthrows"].stop();

    PerfTimers["camp"].start();
    update_make_camp_and_leadership(); // and this, too
    PerfTimers["camp"].stop();
  }

  if (--pulse_violence < 1)
  {
    pulse_violence = DC::PULSE_VIOLENCE;

    PerfTimers["violence"].start();
    perform_violence();
    update_characters();
    affect_update(DC::PULSE_VIOLENCE);
    check_silence_beacons();
    PerfTimers["violence"].stop();
  }

  if (--pulse_tensec < 1)
  {
    pulse_tensec = DC::PULSE_TENSEC;
    PerfTimers["consecrate"].start();
    checkConsecrate(DC::PULSE_TENSEC);
    PerfTimers["consecrate"].stop();
  }

  if (--pulse_weather < 1)
  {
    pulse_weather = DC::PULSE_WEATHER;
    PerfTimers["weather"].start();
    weather_update();
    PerfTimers["weather"].stop();

    PerfTimers["auctionexp"].start();
    TheAuctionHouse.CheckExpire();
    PerfTimers["auctionexp"].stop();
  }

  if (--pulse_regen < 1)
  {
    PerfTimers["pulse_regen"].start();
    // random pulse timer for regen to make tick sleeping impossible
    pulse_regen = number((quint64)DC::PULSE_REGEN - 8 * DC::PASSES_PER_SEC, (quint64)DC::PULSE_REGEN + 5 * DC::PASSES_PER_SEC);
    point_update();
    pulse_takeover();
    affect_update(DC::PULSE_REGEN);
    checkConsecrate(DC::PULSE_REGEN);
    if (!number(0, 2))
    {
      send_hint();
    }
    PerfTimers["pulse_regen"].stop();
  }

  if (--pulse_time < 1)
  {
    pulse_time = DC::PULSE_TIME;
    PerfTimers["pulse_time"].start();

    PerfTimers["zone_update"].start();
    zone_update();
    PerfTimers["zone_update"].stop();

    PerfTimers["time_update"].start();
    time_update();
    PerfTimers["time_update"].stop();

    PerfTimers["food_update"].start();
    food_update();
    PerfTimers["food_update"].stop();

    PerfTimers["affect_update"].start();
    affect_update(DC::PULSE_TIME);
    PerfTimers["affect_update"].stop();

    PerfTimers["update_corpses"].start();
    update_corpses_and_portals();
    PerfTimers["update_corpses"].stop();

    PerfTimers["check_idle"].start();
    check_idle_passwords();
    PerfTimers["check_idle"].stop();

    PerfTimers["quest_update"].start();
    quest_update();
    PerfTimers["quest_update"].stop();

    PerfTimers["leaderboard"].start();
    leaderboard.check(); // good place to put this
    PerfTimers["leaderboard"].stop();

    if (cf.bport == false)
    {
      PerfTimers["check_champ"].start();
      check_champion_and_website_who_list();
      PerfTimers["check_champ"].stop();
    }

    PerfTimers["save_slot"].start();
    save_slot_machines();
    PerfTimers["save_slot"].stop();

    PerfTimers["pulse_hunts"].start();
    pulse_hunts();
    PerfTimers["pulse_hunts"].stop();

    PerfTimers["redo_shop"].start();
    if (!number(0, 47))
    {
      redo_shop_profit();
    }
    PerfTimers["redo_shop"].stop();

    PerfTimers["pulse_time"].stop();
  }
}

/* ******************************************************************
 *  general utility stuff (for local use)                            *
 ****************************************************************** */

/*
 * Turn off echoing (specific to telnet client)
 */
void telnet_echo_off(class Connection *d)
{
  char off_string[] =
      {
          (char)IAC,
          (char)WILL,
          (char)TELOPT_ECHO,
          (char)0,
  };

  SEND_TO_Q(off_string, d);
}

/*
 * Turn on echoing (specific to telnet client)
 */
void telnet_echo_on(class Connection *d)
{
  char on_string[] =
      {
          (char)IAC,
          (char)WONT,
          (char)TELOPT_ECHO,
          (char)TELOPT_NAOFFD,
          (char)TELOPT_NAOCRD,
          (char)0,
  };

  SEND_TO_Q(on_string, d);
}

void telnet_sga(Connection *d)
{
  const char suppress_go_ahead[] = {(char)IAC, (char)WILL, (char)TELOPT_SGA, (char)0};
  SEND_TO_Q(QByteArray(suppress_go_ahead), d);
}

void telnet_ga(Connection *d)
{
  const char go_ahead[] = {(char)IAC, (char)GA, (char)0};
  SEND_TO_Q(QByteArray(go_ahead), d);
}

int do_lastprompt(CharacterPtr ch, const char *arg, cmd_t cmd)
{
  if (ch->getLastPrompt().isEmpty())
    ch->sendln("Last prompt: unset");
  else
    ch->sendln(QStringLiteral("Last prompt: %1").arg(ch->getLastPrompt()));

  return ReturnValue::eSUCCESS;
}

int do_prompt(CharacterPtr ch, const char *arg, cmd_t cmd)
{
  while (*arg == ' ')
    arg++;

  if (ch->isNonPlayer())
  {
    ch->sendln("You're a mob!  You can't set your prompt.");
    return ReturnValue::eFAILURE;
  }

  if (!*arg)
  {
    ch->sendln("Set your prompt to what? Try 'help prompt'.");
    if (!ch->getPrompt().isEmpty())
    {
      ch->send("Current prompt:  ");
      send_to_char(ch->getPrompt(), ch);
      ch->sendln("");
      ch->send("Last prompt: ");
      if (!ch->getLastPrompt().isEmpty())
      {
        send_to_char(ch->getLastPrompt(), ch);
      }
      else
      {
        ch->send("unset");
      }
      ch->sendln("");
    }
    return ReturnValue::eSUCCESS;
  }

  ch->setLastPrompt(ch->getPrompt());
  ch->setPrompt(arg);
  ch->sendln("Ok.");
  return ReturnValue::eSUCCESS;
}

const char *calc_color_align(int align)
{
  if (align <= -351)
    return BOLD RED;
  if (align <= -300)
    return BOLD YELLOW;
  if (align <= 299)
    return BOLD GREY;
  if (align <= 350)
    return BOLD YELLOW;
  return BOLD GREEN;
}

const char *calc_color(int hit, int max_hit)
{
  /* damn whiney players
  int percentage = hit * 100 / max_hit;

  if(percentage >= 100)
    return BOLD GREEN;
  else if(percentage >= 90)
    return GREEN;
  else if(percentage >= 75)
    return BOLD YELLOW;
  else if(percentage >= 50)
    return YELLOW;
  else if(percentage >= 30)
    return RED;
  else if(percentage >= 15)
    return BOLD RED;
  else return BOLD GREY;
*/

  if (hit <= (max_hit / 3))
    return BOLD RED;

  if (hit <= (max_hit / 3) * 2)
    return BOLD YELLOW;

  return GREEN;
}

const char *cond_txtz[] = {
    "excellent condition",
    "a few scratches",
    "slightly hurt",
    "fairly fucked up",
    "bleeding freely",
    "covered in blood",
    "near death",
    "dead as a doornail"};

const char *cond_txtc[] = {
    BOLD GREEN "excellent condition" NTEXT,
    GREEN "a few scratches" NTEXT,
    BOLD YELLOW "slightly hurt" NTEXT,
    YELLOW "fairly fucked up" NTEXT,
    RED "bleeding freely" NTEXT,
    BOLD RED "covered in blood" NTEXT,
    BOLD GREY "near death" NTEXT,
    "dead as a doornail"};

char *calc_condition(CharacterPtr ch, bool colour)
{
  int percent;
  char *cond_txt[8]; // = cond_txtz;

  if (colour)
    memcpy(cond_txt, cond_txtc, sizeof(cond_txtc));
  else
    memcpy(cond_txt, cond_txtz, sizeof(cond_txtz));

  if (ch->getHP() == 0 || GET_MAX_HIT(ch) == 0)
    percent = 0;
  else
    percent = ch->getHP() * 100 / GET_MAX_HIT(ch);

  if (percent >= 100)
    return cond_txt[0];
  else if (percent >= 90)
    return cond_txt[1];
  else if (percent >= 75)
    return cond_txt[2];
  else if (percent >= 50)
    return cond_txt[3];
  else if (percent >= 30)
    return cond_txt[4];
  else if (percent >= 15)
    return cond_txt[5];
  else if (percent >= 0)
    return cond_txt[6];
  else
    return cond_txt[7];
}

QString Connection::createPrompt(void)
{
  QString prompt, buf;
  if (!character || !character->player)
  {
    return {};
  }
  if (showstr_count)
  {
    return QStringLiteral("\n[ Return to continue, (q)uit, (r)efresh, (b)ack, or page number (%1 %2) ]").arg(showstr_page).arg(showstr_count);
  }
  else if (strnew)
  {
    if (character->isPlayer() && isSet(character->player->toggles, Player::PLR_EDITOR_WEB))
    {
      return "Web Editor] ";
    }
    else
    {
      return "*] ";
    }
  }
  else if (hashstr)
  {
    return "] ";
  }
  else if (STATE(this) != Connection::states::PLAYING)
  {
    return {};
  }
  else if (character->isNonPlayer())
  {
    return character->createPrompt();
  }
  else
  {
    if (!isSet(GET_TOGGLES(character), Player::PLR_COMPACT))
      prompt += "\n";
    if (character->getPrompt().isEmpty())
      prompt += "type 'help prompt'> ";
    else
      prompt += character->createPrompt();
  }
  return prompt;
}

CharacterPtr get_charmie(CharacterPtr ch)
{
  if (!ch)
    return 0;

  follow_type *k;
  if (ch->followers)
    for (k = ch->followers; k && k != (follow_type *)0x95959595; k = k->next)
      if (IS_AFFECTED(k->follower, AFF_CHARM))
        return k->follower;

  return {};
}

void write_to_q(QByteArray txt, std::queue<QByteArray> &input_queue)
{
  input_queue.push(txt);
}

QByteArray get_from_q(std::queue<QByteArray> &input_queue)
{
  if (input_queue.empty())
  {
    return {};
  }

  auto dest = input_queue.front();
  input_queue.pop();

  return dest;
}

/* Empty the queues before closing connection */
void flush_queues(class Connection *d)
{
  while (!get_from_q(d->input).isEmpty())
    ;
  if (!d->output.isEmpty())
  {
    write_to_descriptor(d->descriptor, d->output);
  }
}

void DC::free_buff_pool_from_memory(void)
{
  txt_block *curr = {};

  while (bufpool)
  {
    curr = bufpool->next;
    dc_free(bufpool);
    bufpool = curr;
  }
}

void scramble_text(std::string &txt)
{
  for (auto &curr : txt)
  {
    // only scramble letters, but not 'm' cause 'm' is used in ansi codes
    if (number(1, 5) == 5 && ((curr >= 'a' && curr <= 'z') || (curr >= 'A' && curr <= 'Z')) && curr != 'm')
    {
      curr = number(0, 1) ? (char)number('a', 'z') : (char)number('A', 'Z');
    }
  }
}

QString scramble_text(QString input)
{
  for (auto &c : input)
  {
    // only scramble letters, but not 'm' cause 'm' is used in ansi codes
    if (number(1, 5) == 5 && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) && c != 'm')
    {
      c = number(0, 1) ? (char)number('a', 'z') : (char)number('A', 'Z');
    }
  }

  return input;
}

void write_to_output(const char *txt, class Connection *t)
{
  if (txt)
  {
    write_to_output(QByteArray(txt), t);
  }
}

void write_to_output(std::string txt, class Connection *t)
{
  if (!txt.empty())
  {
    write_to_output(QByteArray(txt.c_str()), t);
  }
}

void write_to_output(QString txt, class Connection *t)
{
  if (!txt.isEmpty())
  {
    write_to_output(QByteArray(qPrintable(txt)), t);
  }
}

void write_to_output(QByteArray txt, class Connection *t)
{
  /* if there's no descriptor, don't worry about output */
  if (t->descriptor == 0)
    return;

  if (t->allowColor && !t->isEditing())
  {
    txt = handle_ansi(txt, t->character);
  }
  if (t->character && IS_AFFECTED(t->character, AFF_INSANE) && t->connected == Connection::states::PLAYING)
  {
    txt = scramble_text(txt.toStdString().c_str()).toStdString().c_str();
  }
  t->output.append(txt);
}

/* ******************************************************************
 *  socket handling                                                  *
 ****************************************************************** */

int new_descriptor(int s)
{
  socket_t desc = {};
  socklen_t i = {};
  class Connection *newd = {};
  struct sockaddr_in peer = {};

  /* accept the new connection */
  i = sizeof(peer);
  if (auto return_value = getsockname(s, (struct sockaddr *)&peer, &i) == -1)
  {
    auto saved_errno = errno;
    qDebug("getsockname(%d, &peer, %d) returned %d with errno %d %s", s, i, return_value, saved_errno, strerror(saved_errno));
  }

  if ((desc = accept(s, (struct sockaddr *)&peer, &i)) < 0)
  {
    auto saved_errno = errno;
    qDebug("accept(%d, &peer, %d) returned %d with errno %d %s", s, i, desc, saved_errno, strerror(saved_errno));
    return -1;
  }

  // keep it from blocking
  if (fcntl(desc, F_SETFL, O_NONBLOCK) < 0)
  {
    perror("init_socket : fcntl : nonblock");
    exit(1);
  }

  /* create a new descriptor */
  newd = new Connection;
  newd->setPeerAddress(QHostAddress(inet_ntoa(peer.sin_addr)));

  /* determine if the site is banned */
  if (isbanned(newd->getPeerOriginalAddress()) == BAN_ALL)
  {
    write_to_descriptor(desc, "Your site has been banned from Dark Castle. If you have any\n"
                              "Questions, please email us at:\n"
                              "imps@dcastle.org\n");

    CLOSE_SOCKET(desc);
    logentry(QStringLiteral("Connection attempt denied from [%1]").arg(newd->getPeerOriginalAddress().toString()), OVERSEER, DC::LogChannel::LOG_SOCKET);
    delete newd;
    return 0;
  }

  /* initialize descriptor data */
  newd->descriptor = desc;
  newd->idle_tics = 0;
  newd->idle_time = 0;
  newd->wait = 1;
  newd->output = {};
  newd->next = DC::getInstance()->descriptor_list;
  newd->login_time = time(0);
  DC::getInstance()->descriptor_list = newd;
  newd->connected = Connection::states::PRE_DISPLAY_ENTRANCE;
  return 0;
}

QString Connection::createBlackjackPrompt(void)
{
  if (character)
    return character->createBlackjackPrompt();
  return {};
}

void Connection::setOutput(QString output_buffer)
{
  output = qUtf8Printable(output_buffer);
}

void Connection::appendOutput(QString output_buffer)
{
  output += qUtf8Printable(output_buffer);
}

QByteArray Connection::getOutput(void) const
{
  return output;
}

int Connection::process_output(void)
{
  QByteArray i = output;

  /* now, append the 'real' output */
  i += qUtf8Printable(createBlackjackPrompt());
  i += qUtf8Printable(createPrompt());

  // As long as we're not in telnet character mode then send IAC GA
  if (character && character->getSetting("mode").startsWith("char") == false)
  {
    char go_ahead[] = {(char)IAC, (char)GA, (char)0};
    i += go_ahead;
  }

  int result{};
  if (!prompt_mode)
  { /* && !t->connected) */
    result = writeOutput("\n" + i);
    prompt_mode = 0;
  }
  else
  {
    result = writeOutput(i);
    prompt_mode = 0;
  }
  /* handle snooping: prepend "% " and send to snooper */
  if (snoop_by)
  {
    snoop_by->write_to_output("% ");
    snoop_by->write_to_output(output);
    snoop_by->write_to_output("%%");
  }

  output = {};

  return result;
}

ssize_t Connection::writeOutput(QByteArray txt)
{
  txt.replace("\n", "\r\n");
  if (pending_output_.size() + txt.size() > MAX_PENDING_OUTPUT)
    return flushOutput();

  pending_output_ += txt;
  return flushOutput();
}

ssize_t Connection::flushOutput(void)
{
  while (!pending_output_.isEmpty())
  {
    const auto bytes_written = ::write(descriptor, pending_output_.constData(), pending_output_.size());
    if (bytes_written < 0)
    {
      if (errno == EAGAIN || errno == EWOULDBLOCK)
        return 0;

      logmisc(QStringLiteral("write(%1,-,%2) returned %3 and errno=%4").arg(descriptor).arg(pending_output_.size()).arg(bytes_written).arg(errno));
      pending_output_.clear();
      return errno == EPIPE ? 0 : -1;
    }
    pending_output_.remove(0, bytes_written);
  }
  return 0;
}

ssize_t write_to_descriptor(int desc, QByteArray txt)
{
  if (txt.isEmpty())
    return 0;

  txt.replace("\n", "\r\n");

  auto txtPtr = txt.constData();

  auto total = txt.size();
  do
  {
    auto bytes_written = write(desc, txtPtr, total);
    if (bytes_written < 0)
    {
      if (errno != EAGAIN && errno != EWOULDBLOCK)
      {
        logmisc(QStringLiteral("write(%1,-,%2) returned %3 and errno=%4").arg(desc).arg(total).arg(bytes_written).arg(errno));
        if (errno != EPIPE)
          return -1;
      }
      return 0;
    }
    else
    {
      txtPtr += bytes_written;
      total -= bytes_written;
    }
  } while (total > 0);

  return 0;
}

void telnet_gmcp(Connection *d)
{
  SEND_TO_Q(telnet_will_gmcp, d);
}

QByteArray Connection::parseTelnet(const QByteArray &raw)
{
  QByteArray data;
  for (const auto &c : raw)
  {
    switch (telnet_state_)
    {
    case telnet_state_t::Data:
      if (c == telnet::iac)
        telnet_state_ = telnet_state_t::Command;
      else
        data += c;
      break;

    case telnet_state_t::Command:
      switch (c)
      {
      case telnet::will_opt:
      case telnet::wont_opt:
      case telnet::do_opt:
      case telnet::dont_opt:
        telnet_verb_ = c;
        telnet_state_ = telnet_state_t::Option;
        break;
      case telnet::sb:
        subnegotiation_.clear();
        telnet_state_ = telnet_state_t::Subnegotiation;
        break;
      default:
        telnet_state_ = telnet_state_t::Data;
        break;
      }
      break;

    case telnet_state_t::Option:
      handleTelnetOption(telnet_verb_, c);
      telnet_state_ = telnet_state_t::Data;
      break;

    case telnet_state_t::Subnegotiation:
      if (c == telnet::iac)
        telnet_state_ = telnet_state_t::SubnegotiationCommand;
      else if (subnegotiation_.size() <= MAX_SUBNEGOTIATION_LENGTH)
        subnegotiation_ += c;
      break;

    case telnet_state_t::SubnegotiationCommand:
      if (c == telnet::se)
      {
        if (gmcp && subnegotiation_.startsWith(TELNET_OPTION_GMCP) && subnegotiation_.size() <= MAX_SUBNEGOTIATION_LENGTH)
          handleGMCP(subnegotiation_.sliced(1));
        subnegotiation_.clear();
        telnet_state_ = telnet_state_t::Data;
      }
      else
      {
        if (c == telnet::iac && subnegotiation_.size() <= MAX_SUBNEGOTIATION_LENGTH)
          subnegotiation_ += c;
        telnet_state_ = telnet_state_t::Subnegotiation;
      }
      break;
    }
  }
  return data;
}

void Connection::handleTelnetOption(char verb, char option)
{
  if (option == TELOPT_ECHO && verb == telnet::do_opt)
  {
    server_size_echo = true;
  }
  else if (option == TELNET_OPTION_GMCP && (verb == telnet::do_opt || verb == telnet::dont_opt))
  {
    gmcp = verb == telnet::do_opt;
    gmcp_supports.clear();
    resetGMCP();
  }
}

void Connection::handleGMCP(const QByteArray &message)
{
  const auto space = message.indexOf(' ');
  const auto package = QString::fromUtf8(space == -1 ? message : message.first(space)).toLower();
  const auto json = QJsonDocument::fromJson(space == -1 ? QByteArray() : message.sliced(space + 1));

  if (package == u"core.hello"_s)
  {
    gmcp_client = json[u"client"_s].toString().left(64);
    gmcp_client_version = json[u"version"_s].toString().left(64);
  }
  else if (package == u"core.ping"_s)
  {
    sendGMCP(u"Core.Ping"_s);
  }
  else if (package == u"core.supports.set"_s || package == u"core.supports.add"_s || package == u"core.supports.remove"_s)
  {
    if (package == u"core.supports.set"_s)
      gmcp_supports.clear();

    for (const auto &entry : json.array())
    {
      const auto module = entry.toString().section(' ', 0, 0).toLower().left(64);
      gmcp_supports.removeAll(module);
      if (package != u"core.supports.remove"_s && !module.isEmpty() && gmcp_supports.size() < 64)
        gmcp_supports += module;
    }
    resetGMCP();
  }
  else if (package == u"char.items.inv"_s)
  {
    gmcp_inventory_.reset();
  }
  else if (package == u"char.items.room"_s)
  {
    gmcp_room_items_.reset();
  }
  else if (package == u"char.skills.get"_s)
  {
    if (character && isPlaying() && supportsGMCP(u"Char.Skills"_s))
      sendGMCPSkills(json.object());
  }
  else if (package == u"comm.channel.list"_s)
  {
    gmcp_sent_.remove(u"Comm.Channel.List"_s);
  }
}

void Connection::resetGMCP(void)
{
  gmcp_vitals_.reset();
  gmcp_room_.reset();
  gmcp_sent_.clear();
  gmcp_pass_ = 0;
  gmcp_inventory_.reset();
  gmcp_room_items_.reset();
  gmcp_room_players_.reset();
}

bool Connection::supportsGMCP(QString package) const
{
  package = package.toLower();
  return gmcp && std::ranges::any_of(gmcp_supports, [&package](const QString &module)
                                     { return package == module || package.startsWith(module + '.'); });
}

void Connection::sendGMCP(QString package, QJsonObject data)
{
  if (!gmcp)
    return;

  QByteArray message = telnet_gmcp_begin + package.toUtf8();
  if (!data.isEmpty())
    message += ' ' + QJsonDocument(data).toJson(QJsonDocument::Compact);
  message += telnet_gmcp_end;

  writeOutput(message);
}

void Connection::sendGMCPValue(QString package, const QJsonValue &data)
{
  if (!gmcp)
    return;

  QByteArray json;
  if (data.isObject())
    json = QJsonDocument(data.toObject()).toJson(QJsonDocument::Compact);
  else if (data.isArray())
    json = QJsonDocument(data.toArray()).toJson(QJsonDocument::Compact);
  else
  {
    json = QJsonDocument(QJsonArray{data}).toJson(QJsonDocument::Compact);
    json = json.sliced(1, json.size() - 2);
  }

  writeOutput(telnet_gmcp_begin + package.toUtf8() + ' ' + json + telnet_gmcp_end);
}

void Connection::updateGMCPCached(const QString &package, const QJsonValue &data)
{
  if (gmcp_sent_.value(package, QJsonValue::Undefined) == data)
    return;
  gmcp_sent_[package] = data;
  sendGMCPValue(package, data);
}

extern const char *pc_clss_types[];
extern race_data races[];
extern item_types_t item_types;

static const QStringList gmcp_directions = {u"n"_s, u"e"_s, u"s"_s, u"w"_s, u"u"_s, u"d"_s};

static QString gmcp_plain(const QString &text)
{
  QString result;
  for (qsizetype i = 0; i < text.size(); i++)
  {
    if (text[i] == u'$' && i + 1 < text.size())
    {
      i++;
      if (text[i] == u'$')
        result += u'$';
      else if (!u"0123456789ILRB*"_s.contains(text[i]))
        result += u"$"_s + text[i];
    }
    else if (text[i] == u'\x1b')
    {
      while (i + 1 < text.size() && !text[i].isLetter())
        i++;
    }
    else if (text[i] >= u' ')
      result += text[i];
  }
  return result.trimmed();
}

static QJsonValue gmcp_number(auto value)
{
  return QJsonValue(static_cast<qint64>(value));
}

static QString gmcp_name(Character *viewer, Character *subject)
{
  if (viewer == subject)
    return subject->getName();
  return CAN_SEE(viewer, subject, true) ? QString(GET_SHORT(subject)) : u"someone"_s;
}

void gmcp_channel(Character *to, const QString &channel, Character *talker, const QString &text)
{
  if (!to || !talker || !to->desc || text.isEmpty() || !to->desc->supportsGMCP(u"Comm.Channel.Text"_s))
    return;

  to->desc->sendGMCP(u"Comm.Channel.Text"_s, {{u"channel"_s, channel},
                                              {u"talker"_s, gmcp_name(to, talker)},
                                              {u"text"_s, gmcp_plain(text)}});
}

void Connection::sendGMCPWrongDir(int direction)
{
  if (direction >= 0 && direction < gmcp_directions.size() && supportsGMCP(u"Room.WrongDir"_s))
    sendGMCPValue(u"Room.WrongDir"_s, gmcp_directions[direction]);
}

void Connection::updateGMCP(void)
{
  if (!character || !isPlaying())
    return;

  if (supportsGMCP(u"Char.Vitals"_s))
    updateGMCPVitals();
  if (supportsGMCP(u"Room.Info"_s))
    updateGMCPRoom();

  if (gmcp_pass_++ % 25 != 0 || character->in_room == DC::NOWHERE)
    return;

  updateGMCPCharacter();
  if (supportsGMCP(u"Char.Items"_s))
    updateGMCPItems();
  if (supportsGMCP(u"Room.Players"_s))
    updateGMCPRoomPlayers();
  if (supportsGMCP(u"Group.Info"_s))
    updateGMCPGroup();

  if (supportsGMCP(u"Comm.Channel.List"_s))
  {
    static const QList<std::array<QString, 3>> channels = {
        {u"gossip"_s, u"Gossip"_s, u"gossip"_s},
        {u"auction"_s, u"Auction"_s, u"auction"_s},
        {u"shout"_s, u"Shout"_s, u"shout"_s},
        {u"trivia"_s, u"Trivia"_s, u"trivia"_s},
        {u"dream"_s, u"Dream"_s, u"dream"_s},
        {u"newbie"_s, u"Newbie"_s, u"newbie"_s},
        {u"tell"_s, u"Tell"_s, u"tell"_s},
        {u"gtell"_s, u"Group"_s, u"gtell"_s},
        {u"ctell"_s, u"Clan"_s, u"ctell"_s}};
    QJsonArray list;
    for (const auto &channel : channels)
      list += QJsonObject{{u"name"_s, channel[0]}, {u"caption"_s, channel[1]}, {u"command"_s, channel[2]}};
    updateGMCPCached(u"Comm.Channel.List"_s, list);
  }
}

void Connection::updateGMCPCharacter(void)
{
  const auto ch = character;
  const QString class_name = GET_CLASS(ch) > 0 && GET_CLASS(ch) <= CLASS_MAX_PROD ? QString(pc_clss_types[GET_CLASS(ch)]) : QString();
  const QString race_name = GET_RACE(ch) >= 0 && GET_RACE(ch) <= MAX_RACE ? QString(races[GET_RACE(ch)].singular_name) : QString();

  if (supportsGMCP(u"Char.Name"_s))
    updateGMCPCached(u"Char.Name"_s, QJsonObject{{u"name"_s, ch->getName()},
                                                 {u"fullname"_s, gmcp_plain(ch->getName() + u' ' + ch->title)}});

  if (supportsGMCP(u"Char.Base"_s))
    updateGMCPCached(u"Char.Base"_s, QJsonObject{{u"name"_s, ch->getName()},
                                                 {u"class"_s, class_name},
                                                 {u"race"_s, race_name}});

  if (supportsGMCP(u"Char.Status"_s))
    updateGMCPCached(u"Char.Status"_s, QJsonObject{{u"name"_s, ch->getName()},
                                                   {u"class"_s, class_name},
                                                   {u"race"_s, race_name},
                                                   {u"level"_s, gmcp_number(ch->getLevel())},
                                                   {u"gold"_s, gmcp_number(ch->getGold())},
                                                   {u"xp"_s, gmcp_number(GET_EXP(ch))},
                                                   {u"position"_s, ch->getPositionQString()},
                                                   {u"fighting"_s, ch->fighting ? gmcp_name(ch, ch->fighting) : QString()}});

  if (supportsGMCP(u"Char.Stats"_s))
    updateGMCPCached(u"Char.Stats"_s, QJsonObject{{u"str"_s, gmcp_number(GET_STR(ch))},
                                                  {u"int"_s, gmcp_number(GET_INT(ch))},
                                                  {u"wis"_s, gmcp_number(GET_WIS(ch))},
                                                  {u"dex"_s, gmcp_number(GET_DEX(ch))},
                                                  {u"con"_s, gmcp_number(GET_CON(ch))},
                                                  {u"hitroll"_s, gmcp_number(GET_REAL_HITROLL(ch))},
                                                  {u"damroll"_s, gmcp_number(GET_REAL_DAMROLL(ch))},
                                                  {u"ac"_s, gmcp_number(GET_ARMOR(ch))},
                                                  {u"alignment"_s, gmcp_number(GET_ALIGNMENT(ch))}});

  if (supportsGMCP(u"Char.MaxStats"_s))
    updateGMCPCached(u"Char.MaxStats"_s, QJsonObject{{u"maxhp"_s, gmcp_number(hit_limit(ch))},
                                                     {u"maxmana"_s, gmcp_number(mana_limit(ch))},
                                                     {u"maxmove"_s, gmcp_number(ch->move_limit())},
                                                     {u"maxki"_s, gmcp_number(ki_limit(ch))}});

  if (supportsGMCP(u"Char.Affects"_s))
  {
    QMap<QString, qint64> affects;
    for (auto af = ch->affected; af; af = af->next)
    {
      const auto name = get_skill_name(af->type);
      if (!name.isEmpty())
        affects[name] = qMax<qint64>(affects.value(name, af->duration), af->duration);
    }
    QJsonArray list;
    for (auto it = affects.cbegin(); it != affects.cend(); ++it)
      list += QJsonObject{{u"name"_s, it.key()}, {u"duration"_s, it.value()}};
    updateGMCPCached(u"Char.Affects.List"_s, list);
  }

  if (supportsGMCP(u"Char.Skills"_s))
  {
    QJsonArray groups;
    for (const auto &group : gmcpSkills().keys())
      groups += QJsonObject{{u"name"_s, group}, {u"rank"_s, QString()}};
    updateGMCPCached(u"Char.Skills.Groups"_s, groups);
  }
}

QMap<QString, QMap<QString, qint64>> Connection::gmcpSkills(void) const
{
  QMap<QString, QMap<QString, qint64>> groups;
  for (const auto &[number, skill] : character->skills)
  {
    QString group;
    if (number >= SKILL_SONG_BASE && number <= SKILL_SONG_MAX)
      group = u"songs"_s;
    else if (number >= SKILL_BASE && number <= SKILL_MAX)
      group = u"skills"_s;
    else if (number >= KI_OFFSET && number <= KI_OFFSET + MAX_KI_LIST)
      group = u"ki"_s;
    else if (number >= 1 && number <= MAX_SPL_LIST)
      group = u"spells"_s;

    const auto name = get_skill_name(number);
    if (!group.isEmpty() && !name.isEmpty() && skill.learned > 0)
      groups[group][name] = skill.learned;
  }
  return groups;
}

void Connection::sendGMCPSkills(const QJsonObject &request)
{
  const auto groups = gmcpSkills();
  const auto group = request[u"group"_s].toString().toLower();
  const auto name = request[u"name"_s].toString();

  if (group.isEmpty())
  {
    QJsonArray list;
    for (const auto &entry : groups.keys())
      list += QJsonObject{{u"name"_s, entry}, {u"rank"_s, QString()}};
    sendGMCPValue(u"Char.Skills.Groups"_s, list);
    return;
  }

  const auto skills = groups.value(group);
  if (name.isEmpty())
  {
    QJsonArray list, descs;
    for (auto it = skills.cbegin(); it != skills.cend(); ++it)
    {
      list += it.key();
      descs += u"%1%"_s.arg(it.value());
    }
    sendGMCP(u"Char.Skills.List"_s, {{u"group"_s, group}, {u"list"_s, list}, {u"descs"_s, descs}});
    return;
  }

  for (auto it = skills.cbegin(); it != skills.cend(); ++it)
    if (it.key().compare(name, Qt::CaseInsensitive) == 0)
      sendGMCP(u"Char.Skills.Info"_s, {{u"group"_s, group}, {u"skill"_s, it.key()}, {u"info"_s, u"Learned: %1%"_s.arg(it.value())}});
}

void Connection::updateGMCPItems(void)
{
  const auto ch = character;
  const bool blind = IS_AFFECTED(ch, AFF_BLIND);
  auto item = [](ObjectPtr obj, bool worn)
  {
    QJsonObject entry = {{u"id"_s, gmcp_number(DC::getInstance()->obj_index[obj->vnum_].vnum())},
                         {u"name"_s, gmcp_plain(obj->short_description)},
                         {u"type"_s, item_types.value(static_cast<qsizetype>(obj->obj_flags.type_flag))}};
    if (worn)
      entry[u"attrib"_s] = u"w"_s;
    else if (obj->isContainer())
      entry[u"attrib"_s] = u"c"_s;
    return entry;
  };

  struct ItemList
  {
    QList<QJsonObject> entries;
    QList<qint64> counts;
    QHash<QString, qsizetype> index;

    void add(const QString &key, const std::function<QJsonObject()> &make)
    {
      if (const auto found = index.constFind(key); found != index.cend())
        counts[*found]++;
      else if (entries.size() < MAX_GMCP_ITEMS)
      {
        index[key] = entries.size();
        entries += make();
        counts += 1;
      }
    }
    void add(ObjectPtr obj, const std::function<QJsonObject()> &make)
    {
      add(u"%1 %2"_s.arg(obj->vnum_).arg(obj->short_description), make);
    }
    QJsonArray toJson(void)
    {
      QJsonArray list;
      for (qsizetype i = 0; i < entries.size(); ++i)
      {
        if (counts[i] > 1)
          entries[i][u"count"_s] = counts[i];
        list += entries[i];
      }
      return list;
    }
  };

  size_t inventory = qHashMulti(0, blind);
  for (auto obj = ch->carrying; obj; obj = obj->next_content)
    inventory = qHashMulti(inventory, reinterpret_cast<quintptr>(obj));
  for (const auto obj : ch->equipment)
    inventory = qHashMulti(inventory, reinterpret_cast<quintptr>(obj));

  if (gmcp_inventory_ != inventory)
  {
    gmcp_inventory_ = inventory;
    ItemList items;
    for (const auto obj : ch->equipment)
      if (obj && CAN_SEE_OBJ(ch, obj))
        items.add(u"worn %1"_s.arg(items.entries.size()), [&]()
                  { return item(obj, true); });
    for (auto obj = ch->carrying; obj; obj = obj->next_content)
      if (CAN_SEE_OBJ(ch, obj))
        items.add(obj, [&]()
                  { return item(obj, false); });
    sendGMCP(u"Char.Items.List"_s, {{u"location"_s, u"inv"_s}, {u"items"_s, items.toJson()}});
  }

  auto &room = DC::getInstance()->world[ch->in_room];
  size_t room_items = qHashMulti(0, blind, AWAKE(ch), room.isDark(), static_cast<quint64>(ch->in_room));
  for (auto obj = room.contents; obj; obj = obj->next_content)
    room_items = qHashMulti(room_items, reinterpret_cast<quintptr>(obj));
  for (auto mob = room.people; mob; mob = mob->next_in_room)
    if (mob->isNonPlayer())
      room_items = qHashMulti(room_items, reinterpret_cast<quintptr>(mob));

  if (gmcp_room_items_ != room_items)
  {
    gmcp_room_items_ = room_items;
    ItemList items;
    if (AWAKE(ch))
    {
      for (auto obj = room.contents; obj; obj = obj->next_content)
        if (CAN_SEE_OBJ(ch, obj))
          items.add(obj, [&]()
                    { return item(obj, false); });
      for (auto mob = room.people; mob; mob = mob->next_in_room)
        if (mob != ch && mob->isNonPlayer() && CAN_SEE(ch, mob, true))
          items.add(u"mob %1"_s.arg(QString(GET_SHORT(mob))), [&]()
                    { return QJsonObject{{u"name"_s, gmcp_plain(QString(GET_SHORT(mob)))}, {u"attrib"_s, u"m"_s}}; });
    }
    sendGMCP(u"Char.Items.List"_s, {{u"location"_s, u"room"_s}, {u"items"_s, items.toJson()}});
  }
}

void Connection::updateGMCPRoomPlayers(void)
{
  const auto ch = character;
  QMap<QString, QString> players;
  if (AWAKE(ch))
    for (auto other = DC::getInstance()->world[ch->in_room].people; other; other = other->next_in_room)
      if (other != ch && other->isPlayer() && CAN_SEE(ch, other, true))
        players[other->getName()] = gmcp_plain(other->getName() + u' ' + other->title);

  auto entry = [&players](const QString &name)
  {
    return QJsonObject{{u"name"_s, name}, {u"fullname"_s, players.value(name)}};
  };

  if (!gmcp_room_players_ || gmcp_room_players_room_ != static_cast<qint64>(ch->in_room))
  {
    QJsonArray list;
    for (const auto &name : players.keys())
      list += entry(name);
    sendGMCPValue(u"Room.Players"_s, list);
  }
  else
  {
    for (const auto &name : players.keys())
      if (!gmcp_room_players_->contains(name))
        sendGMCPValue(u"Room.AddPlayer"_s, entry(name));
    for (const auto &name : gmcp_room_players_->keys())
      if (!players.contains(name))
        sendGMCPValue(u"Room.RemovePlayer"_s, name);
  }
  gmcp_room_players_ = players;
  gmcp_room_players_room_ = static_cast<qint64>(ch->in_room);
}

void Connection::updateGMCPGroup(void)
{
  const auto ch = character;
  QJsonObject group;
  if (IS_AFFECTED(ch, AFF_GROUP))
  {
    const auto leader = ch->master ? ch->master : ch;
    QJsonArray members;
    auto add = [&members, ch](CharacterPtr member)
    {
      members += QJsonObject{{u"name"_s, gmcp_plain(QString(GET_SHORT(member)))},
                             {u"hp"_s, gmcp_number(GET_HIT(member))},
                             {u"maxhp"_s, gmcp_number(hit_limit(member))},
                             {u"mana"_s, gmcp_number(GET_MANA(member))},
                             {u"maxmana"_s, gmcp_number(mana_limit(member))},
                             {u"move"_s, gmcp_number(GET_MOVE(member))},
                             {u"maxmove"_s, gmcp_number(member->move_limit())},
                             {u"position"_s, member->getPositionQString()},
                             {u"here"_s, member->in_room == ch->in_room}};
    };
    add(leader);
    for (auto f = leader->followers; f; f = f->next)
      if (f->follower && IS_AFFECTED(f->follower, AFF_GROUP))
        add(f->follower);
    group = {{u"leader"_s, gmcp_plain(QString(GET_SHORT(leader)))}, {u"members"_s, members}};
  }
  updateGMCPCached(u"Group.Info"_s, group);
}

void Connection::updateGMCPVitals(void)
{
  const std::array<qint64, 8> vitals = {GET_HIT(character), hit_limit(character),
                                        GET_MANA(character), mana_limit(character),
                                        GET_MOVE(character), character->move_limit(),
                                        GET_KI(character), ki_limit(character)};
  if (gmcp_vitals_ == vitals)
    return;
  gmcp_vitals_ = vitals;

  sendGMCP(u"Char.Vitals"_s, {{u"hp"_s, vitals[0]},
                              {u"maxhp"_s, vitals[1]},
                              {u"mana"_s, vitals[2]},
                              {u"maxmana"_s, vitals[3]},
                              {u"move"_s, vitals[4]},
                              {u"maxmove"_s, vitals[5]},
                              {u"ki"_s, vitals[6]},
                              {u"maxki"_s, vitals[7]}});
}

void Connection::updateGMCPRoom(void)
{
  if (character->in_room == DC::NOWHERE)
    return;

  auto &room = DC::getInstance()->world[character->in_room];
  const bool holylite = character->isPlayer() && character->player->holyLite;
  const bool visible = holylite || (AWAKE(character) && !IS_AFFECTED(character, AFF_BLIND) && !room.isDark());

  QJsonObject exits;
  qint64 exit_mask = 0;
  for (qsizetype door = 0; visible && door < gmcp_directions.size(); door++)
  {
    const auto exit = room.dir_option[door];
    if (!exit || exit->to_room == DC::NOWHERE)
      continue;
    if (!holylite && (isSet(exit->exit_info, EX_IMM_ONLY) || (isSet(exit->exit_info, EX_CLOSED) && isSet(exit->exit_info, EX_HIDDEN))))
      continue;

    exits[gmcp_directions[door]] = DC::getInstance()->world[exit->to_room].number;
    exit_mask |= 1 << door;
  }

  const std::array<qint64, 3> state = {static_cast<qint64>(character->in_room), visible, exit_mask};
  if (gmcp_room_ == state)
    return;
  gmcp_room_ = state;

  QJsonObject info = {{u"num"_s, room.number}};
  if (visible)
  {
    info[u"name"_s] = gmcp_plain(room.name);
    info[u"zone"_s] = gmcp_plain(DC::getInstance()->zones.value(room.zone).Name());
    info[u"zonenum"_s] = static_cast<qint64>(room.zone);
    if (room.sector_type >= 0 && room.sector_type <= SECT_MAX_SECT)
      info[u"terrain"_s] = sector_types[room.sector_type];
    info[u"exits"_s] = exits;
  }
  sendGMCP(u"Room.Info"_s, info);
}

std::string removeUnprintable(std::string input)
{
  size_t found_pos = input.npos;
  do
  {
    found_pos = input.find('\n');
    if (found_pos != input.npos)
    {
      input.erase(found_pos, 1);
    }
  } while (found_pos != input.npos);

  do
  {
    found_pos = input.find('\b');
    if (found_pos != input.npos)
    {
      input.erase(found_pos, 1);
    }
  } while (found_pos != input.npos);

  return input;
}

QByteArray makePrintable(QByteArray input)
{
  const static QMap<char, QByteArray> replacements = {{'\n', QByteArrayLiteral("\\n")},
                                                      {'\r', QByteArrayLiteral("\\r")},
                                                      {'\b', QByteArrayLiteral("\\b")},
                                                      {'\t', QByteArrayLiteral("\\t")}};
  for (const auto [c, str] : replacements.asKeyValueRange())
  {
    input.replace(c, str);
  }

  return input;
}

/*
 * ASSUMPTION: There will be no newlines in the raw input buffer when this
 * function is called.  We must maintain that before returning.
 */
int process_input(class Connection *t)
{
  size_t eoc_pos = -1;
  size_t erase = 0;
  t->idle_time = 0;

  do
  {
    char c_buffer[8193] = {};
    auto bytes_read = read(t->descriptor, &c_buffer, sizeof(c_buffer) - 1);
    if (bytes_read < 0)
    {
#ifdef EWOULDBLOCK
      if (errno == EWOULDBLOCK)
        errno = EAGAIN;
#endif /* EWOULDBLOCK */
      if (errno != EAGAIN)
      {
        perror("process_input: about to lose connection");
        return -1; /* some error condition was encountered on
                    * read */
      }
      else
        return 0; /* the read would have blocked: just means no
                   * data there but everything's okay */
    }
    else if (bytes_read == 0)
    {
      if (t->character && GET_NAME(t->character))
      {
        // logsocket(u"Connection broken by peer %1 playing %2."_s.arg(t->getPeerAddress().toString()).arg(GET_NAME(t->character)));
      }
      else
      {
        // logsocket(u"Connection broken by peer %1 not playing a character."_s.arg(t->getPeerAddress().toString()));
      }

      return -1;
    }
    QByteArray buffer = t->parseTelnet(QByteArray(c_buffer, bytes_read));
    // erase everything except:
    // visible ASCII characters
    // \b (backspace)
    // \x7F (delete)
    // \n (new line)
    buffer.erase(std::remove_if(buffer.begin(), buffer.end(), [](char c)
                                { return (c < ' ' || c > '~') &&
                                         c != '\b' &&   // backspace
                                         c != '\x7F' && // delete
                                         c != '\n'; }),
                 buffer.end());

    t->inbuf += buffer;

    if (t->server_size_echo)
    {
      write_to_descriptor(t->descriptor, buffer);
    }
    // qDebug("[%s](%lld)", qPrintable(makePrintable(t->inbuf)), t->inbuf.size());
    //  Keep looping until client sends us a \n or
    //  if read() above has nothing then we return
  } while (t->inbuf.indexOf('\n') == -1);

  do
  {
    eoc_pos = -1;
    erase = 0;
    auto nl_pos = t->inbuf.indexOf('\n');
    if (nl_pos != -1 && nl_pos <= eoc_pos)
    {
      eoc_pos = nl_pos;
      erase = 1;
    }

    auto buffer = t->inbuf.sliced(0, eoc_pos);
    t->inbuf.remove(0, eoc_pos + erase);

    if (t->character == nullptr || t->character->isMortalPlayer())
    {
      buffer = remove_all_codes(buffer);
    }

    // Only search for pipe (|) when not editing
    if (!t->isEditing())
    {
      size_t pipe_pos = 0;
      do
      {
        pipe_pos = buffer.indexOf('|');
        if (pipe_pos != -1)
        {
          auto new_buffer = buffer.sliced(0, pipe_pos);
          write_to_q(new_buffer, t->input);

          buffer.remove(0, pipe_pos + 1);
        }
        else
        {
          write_to_q(buffer, t->input);
        }
      } while (pipe_pos != -1);
    }
    else
    {
      write_to_q(buffer, t->input);
    }
  } while (t->inbuf.indexOf('\n') != -1);

  /*
          else
          {
            // gods can use $codes but only ones for color UNLESS inside a MOBProg editor
            // I have to let them use $codes inside the editor or they can't write MOBProgs
            // tmp_ptr is just so I don't have to put ptr+1 7 times....
            tmp_ptr = (ptr + 1);
            if (isdigit(*tmp_ptr) || *tmp_ptr == 'I' || *tmp_ptr == 'L' ||
                *tmp_ptr == '*' || *tmp_ptr == 'R' ||
                *tmp_ptr == 'B' || t->connected == Connection::states::EDIT_MPROG ||
                t->connected == Connection::states::EDITING)
            { // write it like normal
              *write_point++ = *ptr;
              space_left--;
            }
            else if (space_left > 2)
            { // any other code, double up the $
              *write_point++ = *ptr;
              *write_point++ = '$';
              space_left -= 2;
            }
            else
              space_left = 0; // if no space left, so it truncates properly
                              // do nothing, which junks the $
          }
        }
        else if (isascii(*ptr) && isprint(*ptr))
        {
          *write_point++ = *ptr;
          space_left--;
        }
      }

      *write_point = '\0';

      if ((space_left <= 0) && (ptr < nl_pos))
      {
        std::string buffer;

        buffer = fmt::format("Line too long.  Truncated to:\n{}\n", tmp);
        if (write_to_descriptor(t->descriptor, buffer) < 0)
          return -1;
      }
      if (t->snoop_by)
      {
        SEND_TO_Q("% ", t->snoop_by);
        SEND_TO_Q(tmp, t->snoop_by);
        SEND_TO_Q("\n", t->snoop_by);
      }
      failed_subst = 0;

      if (!tmp.empty() && tmp[0] == '!')
      {
        tmp = t->last_input;
      }

      else if (!tmp.empty() && tmp[0] == '^')
      {
        if (!(failed_subst = perform_subst(t, t->last_input.data(), tmp.data())))
          t->last_input = tmp;
      }
      else
        t->last_input = tmp;

      if (!failed_subst)
        write_to_q(tmp, t->input, 0);


  //  while (ISNEWL(*nl_pos) || (t->connected != Connection::states::WRITE_BOARD && t->connected != Connection::states::EDITING && t->connected != Connection::states::EDIT_MPROG && *nl_pos == '|'))
  //    nl_pos++;

  // see if there's another newline in the input buffer

    read_point = ptr = nl_pos;
    for (nl_pos = {}; *ptr && !nl_pos; ptr++)
      if (ISNEWL(*ptr) || (t->connected != Connection::states::WRITE_BOARD && t->connected != Connection::states::EDITING && t->connected != Connection::states::EDIT_MPROG && *ptr == '|'))
        nl_pos = ptr;

  }
  //
  // now move the rest of the buffer up to the beginning for the next pass
  //
      write_point = t->inbuf.data();
    while (*read_point)
      *(write_point++) = *(read_point++);
    *write_point = '\0';
  */

  return 1;
}

/*
 * perform substitution for the '^..^' csh-esque syntax
 * orig is the orig std::string (i.e. the one being modified.
 * subst contains the substition std::string, i.e. "^telm^tell"
 */
int perform_subst(class Connection *t, char *orig, char *subst)
{
  char new_subst[MAX_INPUT_LENGTH + 5];

  char *first, *second, *strpos;

  /*
   * first is the position of the beginning of the first std::string (the one
   * to be replaced
   */
  first = subst + 1;

  /* now find the second '^' */
  if (!(second = strchr(first, '^')))
  {
    SEND_TO_Q("Invalid substitution.\n", t);
    return 1;
  }
  /* terminate "first" at the position of the '^' and make 'second' point
   * to the beginning of the second std::string */
  *(second++) = '\0';

  /* now, see if the contents of the first std::string appear in the original */
  if (!(strpos = strstr(orig, first)))
  {
    SEND_TO_Q("Invalid substitution.\n", t);
    return 1;
  }
  /* now, we construct the new std::string for output. */

  /* first, everything in the original, up to the std::string to be replaced */
  strncpy(new_subst, orig, (strpos - orig));
  new_subst[(strpos - orig)] = '\0';

  /* now, the replacement std::string */
  strncat(new_subst, second, (MAX_INPUT_LENGTH - strlen(new_subst) - 1));

  /* now, if there's anything left in the original after the std::string to
   * replaced, copy that too. */
  if (((strpos - orig) + strlen(first)) < strlen(orig))
    strncat(new_subst, strpos + strlen(first),
            (MAX_INPUT_LENGTH - strlen(new_subst) - 1));

  /* terminate the std::string in case of an overflow from strncat */
  new_subst[MAX_INPUT_LENGTH - 1] = '\0';
  strcpy(subst, new_subst);

  return 0;
}

// return 1 on success
// return 0 if we quit everyone out at the bottom
int close_socket(class Connection *d)
{
  QString buf;
  class Connection *temp;
  // int32_t target_idnum = -1;
  if (!d)
    return 0;
  flush_queues(d);

  // Don't close STDOUT since testDC creates Character class objects with a Connection class descriptor set to
  // STDOUT_FILENO across multiple tests.
  if (d->descriptor != STDOUT_FILENO)
    CLOSE_SOCKET(d->descriptor);

  /* Forget snooping */
  if (d->snooping)
    d->snooping->snoop_by = {};

  if (d->snoop_by)
  {
    SEND_TO_Q("Your victim is no longer among us.\n", d->snoop_by);
    d->snoop_by->snooping = {};
  }

  // Force descriptors to send tilde (~) or "/s" to finish in-progress edits
  if (d->hashstr)
  {
    auto idiotbuf = u"\n~\n"_s;
    string_hash_add(d, idiotbuf);
  }
  if (d->strnew && (d->character->isNonPlayer() || !isSet(d->character->player->toggles, Player::PLR_EDITOR_WEB)))
  {
    auto idiotbuf = u"/s\n"_s;
    d->editor_parse_line(idiotbuf);
  }
  if (d->character)
  {
    // target_idnum = GET_IDNUM(d->character);
    if (d->isPlaying() || d->isEditing())
    {
      d->character->save_char_obj();
      // clan area stuff
      extern void check_quitter(CharacterPtr ch);
      check_quitter(d->character);

      // end any performances
      if (IS_SINGING(d->character))
        do_sing(d->character, "stop");

      act("$n has lost $s link.", d->character, 0, 0, TO_ROOM, 0);

      if (IS_AFFECTED(d->character, AFF_CANTQUIT))
      {
        logsocket(QStringLiteral("%1@%2 has disconnected from room %3 with CANTQUIT.").arg(d->character->getName()).arg(d->getPeerFullAddressString()).arg(DC::getInstance()->world[d->character->in_room].number));
      }
      else
      {
        logsocket(QStringLiteral("%1@%2 has disconnected from room %3.").arg(d->character->getName()).arg(d->getPeerFullAddressString()).arg(DC::getInstance()->world[d->character->in_room].number));
      }
      d->character->desc = {};
    }
    else
    {
      auto buf = u"Losing player: %1."_s
                     .arg(GET_NAME(d->character) ? GET_NAME(d->character) : "<null>");
      logentry(buf, 111, DC::LogChannel::LOG_SOCKET);
      free_char(d->character, Trace("close_socket"));
      d->character = {};
    }
  }

  /* JE 2/22/95 -- part of my unending quest to make switch stable */
  if (d->original_character && d->original_character->desc)
    d->original_character->desc = {};

  // if we're closing the socket that is next to be processed, we want to
  // go ahead and move on to the next one
  if (d == next_d)
    next_d = d->next;

  REMOVE_FROM_LIST(d, DC::getInstance()->descriptor_list, next);

  if (d->showstr_head)
    dc_free(d->showstr_head);
  if (d->showstr_count)
    dc_free(d->showstr_vector);

  delete d;
  d = {};

  /*  if(DC::getInstance()->descriptor_list == nullptr)
  {
    // if there is NOONE on (everyone got disconnected) loop through and
    // boot all of the linkdeads.  That way if the mud's link is cut, the
    // first person back on can't RK everyone
    CharacterPtr  next_i;
    for(CharacterPtr  i = character_list; i; i = next_i) {
       next_i = i->next;
       if(i->isNonPlayer())
         continue;
       do_quit(i, "", cmd_t::SAVE_SILENTLY);
    }
    return 0;
  }*/
  return 1;
}

void check_idle_passwords(void)
{
  class Connection *d, *next_d;

  for (d = DC::getInstance()->descriptor_list; d; d = next_d)
  {
    next_d = d->next;
    if (STATE(d) != Connection::states::GET_OLD_PASSWORD && STATE(d) != Connection::states::GET_NAME)
      continue;
    if (!d->idle_tics)
    {
      d->idle_tics++;
      continue;
    }
    else if (d->idle_tics > 5)
    {
      telnet_echo_on(d);
      SEND_TO_Q("\nTimed out... goodbye.\n", d);
      STATE(d) = Connection::states::CLOSE;
    }
  }
}

void report_debug_logging()
{
  logentry(QStringLiteral("Name: [%1] Last cmd: [%2] Last room: [%3]").arg(DC::getInstance()->last_char_name).arg(DC::getInstance()->last_processed_cmd).arg(DC::getInstance()->last_char_room), ANGEL, DC::LogChannel::LOG_BUG);
}

void DC::crash_hotboot(void)
{
  class Connection *d = {};
  extern int try_to_hotboot_on_crash;
  extern int died_from_sigsegv;

  // This can be dangerous, because if we had a SIGSEGV due to a descriptor being
  // invalid, we're going to do it again.  That's why we put in extern int died_from_sigsegv
  // sigsegv = # of times we've crashed from SIGSEGV

  for (d = descriptor_list; d && died_from_sigsegv < 2; d = d->next)
  {
    write_to_descriptor(d->descriptor, "Mud crash detected.\n");
  }

  // attempt to hotboot
  if (try_to_hotboot_on_crash)
  {
    for (d = descriptor_list; d && died_from_sigsegv < 2; d = d->next)
    {
      write_to_descriptor(d->descriptor, "Attempting to recover with a hotboot.\n");
    }
    logentry(QStringLiteral("Attempting to hotboot from the crash."), ANGEL, DC::LogChannel::LOG_BUG);
    write_hotboot_file();
    // we shouldn't return from there unless we failed
    logentry(QStringLiteral("Hotboot crash recovery failed.  Exiting."), ANGEL, DC::LogChannel::LOG_BUG);
    for (d = descriptor_list; d && died_from_sigsegv < 2; d = d->next)
    {
      write_to_descriptor(d->descriptor, "Hotboot failed giving up.\n");
    }
  }

  for (d = descriptor_list; d && died_from_sigsegv < 2; d = d->next)
  {
    write_to_descriptor(d->descriptor, "Giving up, goodbye.\n");
  }
}

void crashill(int sig)
{
  report_debug_logging();
  logentry(QStringLiteral("Recieved SIGFPE (Illegal Instruction)"), ANGEL, DC::LogChannel::LOG_BUG);
  DC::getInstance()->crash_hotboot();
  logentry(QStringLiteral("Mud exiting from SIGFPE."), ANGEL, DC::LogChannel::LOG_BUG);
  exit(0);
}

void crashfpe(int sig)
{
  report_debug_logging();
  logentry(QStringLiteral("Recieved SIGFPE (Arithmetic Error)"), ANGEL, DC::LogChannel::LOG_BUG);
  DC::getInstance()->crash_hotboot();
  logentry(QStringLiteral("Mud exiting from SIGFPE."), ANGEL, DC::LogChannel::LOG_BUG);
  exit(0);
}

void crashsig(int sig)
{
  extern int died_from_sigsegv;
  died_from_sigsegv++;
  if (died_from_sigsegv > 3)
  { // panic! error is in log...lovely  just give up
    exit(0);
  }
  if (died_from_sigsegv > 2)
  { // panic! try to log and get out
    logentry(QStringLiteral("Hit 'died_from_sigsegv > 2'"), ANGEL, DC::LogChannel::LOG_BUG);
    exit(0);
  }
  report_debug_logging();
  logentry(QStringLiteral("Recieved SIGSEGV (Segmentation fault)"), ANGEL, DC::LogChannel::LOG_BUG);
  DC::getInstance()->crash_hotboot();
  logentry(QStringLiteral("Mud exiting from SIGSEGV."), ANGEL, DC::LogChannel::LOG_BUG);
  exit(0);
}

void unrestrict_game(int sig)
{
  extern ban_list_element *ban_list;
  extern int num_invalid;

  logentry(QStringLiteral("Received SIGUSR2 - completely unrestricting game (emergent)"),
           ANGEL, DC::LogChannel::LOG_GOD);
  ban_list = {};
  restrict = 0;
  num_invalid = 0;
}

void hupsig(int sig)
{
  logentry(QStringLiteral("Received SIGHUP, SIGINT, or SIGTERM.  Shutting down..."), 0, DC::LogChannel::LOG_MISC);
  abort(); /* perhaps something more elegant should
            * substituted */
}

void sigusr1(int sig)
{
  do_not_save_corpses = 1;
  logentry(QStringLiteral("Writing sockets to file for hotboot recovery."), 0, DC::LogChannel::LOG_MISC);
  if (!DC::getInstance()->write_hotboot_file())
  {
    logentry(QStringLiteral("Hotboot failed.  Closing all sockets."), 0, DC::LogChannel::LOG_MISC);
  }
}

#ifndef WIN32
void sigchld(int sig)
{
  struct rusage ru;
  wait3(nullptr, WNOHANG, &ru);
}
#endif
/*
 * This is an implementation of signal() using sigaction() for portability.
 * (sigaction() is POSIX; signal() is not.)  Taken from Stevens' _Advanced
 * Programming in the UNIX Environment_.  We are specifying that all system
 * calls _not_ be automatically restarted for uniformity, because BSD systems
 * do not restart select(), even if SA_RESTART is used.
 *
 * Note that NeXT 2.x is not POSIX and does not have sigaction; therefore,
 * I just define it to be the old signal.  If your system doesn't have
 * sigaction either, you can use the same fix.
 *
 * SunOS Release 4.0.2 (sun386) needs this too, according to Tim Aldric.
 */

#define my_signal(signo, func) signal(signo, func)

void signal_handler(int signal, siginfo_t *si, void *)
{
  logf(IMMORTAL, DC::LogChannel::LOG_BUG, "signal_handler: signo=%d errno=%d code=%d "
                                          "pid=%d uid=%d status=%d utime=%llu stime=%llu value=%d "
                                          "int=%d ptr=%p overrun=%d timerid=%d addr=%p band=%ld "
                                          "fd=%d",
       si->si_signo, si->si_errno, si->si_code,
       si->si_pid, si->si_uid, si->si_status, si->si_utime, si->si_stime, si->si_value.sival_int,
       si->si_int, si->si_ptr, si->si_overrun, si->si_timerid, si->si_addr, si->si_band,
       si->si_fd);

  if (signal == SIGINT || signal == SIGTERM)
  {
    abort();
  }
  if (signal == SIGHUP)
  {
    char **new_argv = {};
    extern int do_not_save_corpses;
    do_not_save_corpses = 1;
    send_to_all(QStringLiteral("Hot reboot by SIGHUP.\n"));
    logentry(QStringLiteral("Hot reboot by SIGHUP.\n"), ANGEL, DC::LogChannel::LOG_GOD);
    logentry(QStringLiteral("Writing sockets to file for hotboot recovery."), 0, DC::LogChannel::LOG_MISC);
    if (!DC::getInstance()->write_hotboot_file())
    {
      logentry(QStringLiteral("Hotboot failed.  Closing all sockets."), 0, DC::LogChannel::LOG_MISC);
    }
  }
}

void signal_setup(void)
{
  sigset_t set;
  sigfillset(&set);
  sigprocmask(SIG_UNBLOCK, &set, nullptr);

  // Hot reboots the game
  my_signal(SIGUSR1, sigusr1);

  /*
   * user signal 2: unrestrict game.  Used for emergencies if you lock
   * yourself out of the MUD somehow.  (Duh...)
   */
  my_signal(SIGUSR2, unrestrict_game);

  /*
   * set up the deadlock-protection so that the MUD aborts itself if it gets
   * caught in an infinite loop for more than 3 minutes.  Doesn't work with
   * OS/2.
   */
  /* just to be on the safe side: */
  struct sigaction sahup;
  memset(&sahup, 0, sizeof(sahup));
  sahup.sa_sigaction = signal_handler;
  sigemptyset(&sahup.sa_mask);
  sahup.sa_flags = SA_SIGINFO;
  sahup.sa_restorer = {};
  sigaction(SIGHUP, &sahup, nullptr);

  my_signal(SIGTERM, hupsig);
  my_signal(SIGPIPE, SIG_IGN);
  my_signal(SIGALRM, SIG_IGN);
  signal(SIGCHLD, sigchld); // hopefully kill zombies

  // my_signal(SIGSEGV, crashsig);  // catch null->blah
  my_signal(SIGFPE, crashfpe); // catch x / 0
  my_signal(SIGILL, crashill); // catch illegal instruction
}

/* ****************************************************************
 *       Public routines for system-to-player-communication        *
 **************************************************************** */

void send_to_char_regardless(QString messg, CharacterPtr ch)
{
  if (ch->desc && !messg.isEmpty())
  {
    SEND_TO_Q(messg, ch->desc);
  }
}

void send_to_char_regardless(std::string messg, CharacterPtr ch)
{
  if (ch->desc && !messg.empty())
  {
    SEND_TO_Q(messg, ch->desc);
  }
}

void send_to_char_nosp(const char *messg, CharacterPtr ch)
{
  char *tmp = str_nospace(messg);
  ch->send(tmp);
  dc_free(tmp);
}

void send_to_char_nosp(QString messg, CharacterPtr ch)
{
  send_to_char_nosp(messg.toStdString().c_str(), ch);
}

void record_msg(QString messg, CharacterPtr ch)
{
  if (messg.isEmpty() || !ch->isImmortalPlayer())
    return;

  if (ch->player->away_msgs.size() < 1000)
  {
    ch->player->away_msgs.push_back(messg);
  }
}

int do_awaymsgs(CharacterPtr ch, const char *argument, cmd_t cmd)
{
  int lines = 0;
  QString tmp;

  if (ch->isNonPlayer())
    return ReturnValue::eFAILURE;

  if (ch->player->away_msgs.isEmpty())
  {
    SEND_TO_Q("No messages have been recorded.\n", ch->desc);
    return ReturnValue::eSUCCESS;
  }

  // Show 23 lines of text, then stop
  while (!ch->player->away_msgs.isEmpty())
  {
    tmp = ch->player->away_msgs.front();
    SEND_TO_Q(tmp, ch->desc);
    ch->player->away_msgs.pop_back();

    if (++lines == 23)
    {
      SEND_TO_Q("\nMore msgs available. Type awaymsgs to see them\n",
                ch->desc);
      break;
    }
  }

  return ReturnValue::eSUCCESS;
}

void check_for_awaymsgs(CharacterPtr ch)
{
  if (!ch)
    return;

  if (ch->isNonPlayer())
    return;

  if (ch->player->away_msgs.isEmpty())
  {
    return;
  }

  ch->send("You have unviewed away messages. ");
  ch->sendln("Type awaymsgs to view them.");
}

void send_to_char(QString messg, CharacterPtr ch)
{
  if (ch->isNonPlayer() && !ch->desc && MOBtrigger && !messg.isEmpty())
    ch->getDC()->mprog_act_trigger(messg.toStdString(), ch, 0, 0, 0);
  if (ch->isNonPlayer() && !ch->desc && !selfpurge && MOBtrigger && !messg.isEmpty())
    ch->oprog_act_trigger(messg);

  if (!selfpurge && (ch->desc && !messg.isEmpty()) && (!is_busy(ch)))
  {
    SEND_TO_Q(messg, ch->desc);
  }
}

void DC::sendAll(QString message)
{
  if (message.isEmpty())
  {
    return;
  }

  for (auto i = descriptor_list; i; i = i->next)
  {
    if (i->connected == Connection::states::PLAYING)
    {
      i->send(message);
    }
  }
}

void send_to_all(QString message)
{
  class Connection *i;

  if (!message.isEmpty())
  {
    for (i = DC::getInstance()->descriptor_list; i; i = i->next)
    {
      if (!i->connected)
      {
        SEND_TO_Q(message.toStdString().c_str(), i);
      }
    }
  }
}

void ansi_color(const char *txt, CharacterPtr ch)
{
  // mobs don't have toggles, so they automatically get ansi on
  if (txt != nullptr && ch->desc != nullptr)
  {
    if (!ch->isNonPlayer() &&
        !isSet(GET_TOGGLES(ch), Player::PLR_ANSI) &&
        !isSet(GET_TOGGLES(ch), Player::PLR_VT100))
      return;
    else if (!ch->isNonPlayer() &&
             isSet(GET_TOGGLES(ch), Player::PLR_VT100) &&
             !isSet(GET_TOGGLES(ch), Player::PLR_ANSI))
    {
      if ((!strcmp(txt, GREEN)) || (!strcmp(txt, RED)) || (!strcmp(txt, BLUE)) || (!strcmp(txt, BLACK)) || (!strcmp(txt, CYAN)) || (!strcmp(txt, GREY)) || (!strcmp(txt, EEEE)) || (!strcmp(txt, YELLOW)) || (!strcmp(txt, PURPLE)))
        return;
    }
    ch->send(txt);
    return;
  }
}

void send_info(QString messg)
{
  send_info(messg.toStdString().c_str());
}

void send_info(std::string messg)
{
  send_info(messg.c_str());
}

void send_info(const char *messg)
{
  class Connection *i;

  if (messg)
    for (i = DC::getInstance()->descriptor_list; i; i = i->next)
    {
      if (!(i->character) ||
          !isSet(i->character->misc, DC::LogChannel::CHANNEL_INFO))
        continue;
      if ((!i->connected) && !is_busy(i->character))
        SEND_TO_Q(messg, i);
    }
}

void send_to_outdoor(const char *messg)
{
  class Connection *i;

  if (messg)
    for (i = DC::getInstance()->descriptor_list; i; i = i->next)
      if (!i->connected)
        if (OUTSIDE(i->character) && !is_busy(i->character))
          SEND_TO_Q(messg, i);
}

void send_to_zone(const char *messg, int zone)
{
  class Connection *i = {};
  if (messg)
  {
    for (i = DC::getInstance()->descriptor_list; i; i = i->next)
    {
      if (!i->connected && !is_busy(i->character) && i->character->in_room != DC::NOWHERE && DC::getInstance()->world[i->character->in_room].zone == zone)
      {
        SEND_TO_Q(messg, i);
      }
    }
  }
}

void send_to_room(QString messg, room_t room, bool awakeonly, CharacterPtr nta)
{
  CharacterPtr i = {};

  // If a megaphone goes off when in someone's inventory this happens
  if (room == DC::NOWHERE)
    return;

  if (!DC::getInstance()->rooms.contains(room) || !DC::getInstance()->world[room].people)
  {
    return;
  }
  if (!messg.isEmpty())
    for (i = DC::getInstance()->world[room].people; i; i = i->next_in_room)
      if (i->desc && !is_busy(i) && nta != i)
        if (!awakeonly || GET_POS(i) > position_t::SLEEPING)
          SEND_TO_Q(messg, i->desc);
}

bool is_busy(CharacterPtr ch)
{
  if (ch->desc && ch->desc->isEditing())
  {
    return true;
  }

  return false;
}

QString Player::perform_alias(QString orig)
{
  auto arguments = orig.split(' ');
  auto arg1 = arguments.value(0);

  if (arg1.isEmpty() || aliases_.isEmpty() || !aliases_.contains(arg1))
  {
    return orig;
  }

  auto command = aliases_[arg1];
  arguments.pop_front();
  arguments.push_front(command);

  return arguments.join(' ');
}

void skip_spaces(char **string)
{
  for (; **string && isspace(**string); (*string)++)
    ;
}

char *any_one_arg(char *argument, char *first_arg)
{
  skip_spaces(&argument);

  while (*argument && !isspace(*argument))
  {
    *(first_arg++) = LOWER(*argument);
    argument++;
  }

  *first_arg = '\0';
  return argument;
}

bool is_multi(CharacterPtr ch)
{
  for (Connection *d = DC::getInstance()->descriptor_list; d; d = d->next)
  {
    if (d->character != nullptr && strcmp(GET_NAME(ch), GET_NAME(d->character)) && d->getPeerOriginalAddress() == ch->desc->getPeerOriginalAddress())
    {
      return true;
    }
  }

  return false;
}

void warn_if_duplicate_ip(CharacterPtr ch)
{
  char buf[256];
  int highlev = 51;

  std::list<multiplayer> multi_list;

  for (Connection *d = DC::getInstance()->descriptor_list; d; d = d->next)
  {
    if (d->character &&
        strcmp(GET_NAME(ch), GET_NAME(d->character)) &&
        !strcmp(d->getPeerOriginalAddress().toString().toStdString().c_str(), ch->desc->getPeerOriginalAddress().toString().toStdString().c_str()))
    {
      multiplayer m;
      m.host = d->getPeerAddress();
      m.name1 = GET_NAME(ch);
      m.name2 = GET_NAME(d->character);

      multi_list.push_back(m);

      highlev = MAX(d->character->getLevel(), ch->getLevel());
      highlev = MAX(highlev, OVERSEER);

      // Mark both characters as multi-playing until they log out
      // This will be used elsewhere to enable automatic logging
      if (ch->player)
      {
        ch->player->multi = true;
      }

      if (d->character->player)
      {
        d->character->player->multi = true;
      }
    }
  }

  for (std::list<multiplayer>::iterator i = multi_list.begin(); i != multi_list.end(); ++i)
  {
    logf(108, DC::LogChannel::LOG_WARNING, "MultipleIP: %s -> %s / %s ", (*i).host.toString().toStdString().c_str(), (*i).name1.toStdString().c_str(), (*i).name2.toStdString().c_str());
  }
}

int do_editor(CharacterPtr ch, const char *argument, cmd_t cmd)
{
  char arg1[MAX_INPUT_LENGTH];
  if (argument == 0)
    return ReturnValue::eFAILURE;

  if (ch->isNonPlayer())
    return ReturnValue::eFAILURE;

  csendf(ch, "Current editor: %s\n\n", isSet(ch->player->toggles, Player::PLR_EDITOR_WEB) ? "web" : "game");

  one_argument(argument, arg1);

  if (*arg1)
  {
    if (!strcmp(arg1, "web"))
    {
      SET_BIT(ch->player->toggles, Player::PLR_EDITOR_WEB);
      ch->sendln("Changing to web editor.");
      ch->sendln("Ok.");
      return ReturnValue::eSUCCESS;
    }
    else if (!strcmp(arg1, "game"))
    {
      REMOVE_BIT(ch->player->toggles, Player::PLR_EDITOR_WEB);
      ch->sendln("Changing to in game line editor.");
      ch->sendln("Ok.");
      return ReturnValue::eSUCCESS;
    }
  }

  ch->sendln("Usage: editor <type>");
  ch->sendln("Where type can be:");
  ch->sendln("web    - use online web editor");
  ch->sendln("game   - use in game line editor");

  return ReturnValue::eSUCCESS;
}

Proxy::Proxy(QString h)
    : header(h)
{
  QStringList elements = h.split(' ');

  if (elements.size() >= 2 && elements.at(0).indexOf("PROXY") == 0)
  {
    QString arg2 = elements.at(1);
    if (arg2 == "TCP4")
    {
      inet_protocol_family = inet_protocol_family_t::TCP4;
    }
    else if (arg2 == "TCP6")
    {
      inet_protocol_family = inet_protocol_family_t::TCP6;
    }
    else if (arg2 == "UNKNOWN")
    {
      inet_protocol_family = inet_protocol_family_t::UNKNOWN;
    }
    else
    {
      inet_protocol_family = inet_protocol_family_t::UNRECOGNIZED;
      logf(IMMORTAL, DC::LogChannel::LOG_BUG, QStringLiteral("Unrecognized PROXY inet protocol family in arg2 [%1]").arg(arg2));
    }
  }

  if (elements.size() >= 3)
  {
    source_address = QHostAddress(elements.at(2));
  }

  if (elements.size() >= 4)
  {
    destination_address = QHostAddress(elements.at(3));
  }

  if (elements.size() >= 5)
  {
    QString arg5 = elements.at(4);

    bool ok = false;
    source_port = arg5.toUInt(&ok);
    if (!ok)
    {
      logf(IMMORTAL, DC::LogChannel::LOG_BUG, QStringLiteral("Invalid source port [%1]").arg(arg5));
      return;
    }
  }

  if (elements.size() >= 6)
  {
    QString arg6 = elements.at(4);

    bool ok = false;
    destination_port = arg6.toUInt(&ok);
    if (!ok)
    {
      logf(IMMORTAL, DC::LogChannel::LOG_BUG, QStringLiteral("Invalid source port [%1]").arg(arg6));
      return;
    }

    active = true;
  }
}