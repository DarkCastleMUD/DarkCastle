/***************************************************************************
 *  file: interp.c , Command interpreter module.      Part of DIKUMUD      *
 *  Usage: Procedures interpreting user command                            *
 *  Copyright (C) 1990, 1991 - see 'license.doc' for complete information. *
 *                                                                         *
 *  Copyright (C) 1992, 1993 Michael Chastain, Michael Quan, Mitchell Tse  *
 *  Performance optimization and bug fixes by MERC Industries.             *
 *  You can use our stuff in any way you like whatsoever so long as ths   *
 *  copyright notice remains intact.  If you like it please drop a line    *
 *  to mec\@garnet.berkeley.edu.                                            *
 *                                                                         *
 *  This is free software and you are benefitting.  We hope that you       *
 *  share your changes too.  What goes around, comes around.               *
 ***************************************************************************/
/* Revision History                                                        */
/* 12/08/2003   Onager   Added chop_half() to work like half_chop() but    */
/*                       chopping off the last word.                       */
/***************************************************************************/
/* $Id: interp.cpp,v 1.200 2015/06/14 02:38:12 pirahna Exp $ */

#include <fmt/format.h>
#include <qcompare.h>
#include <qsharedpointer.h>
#include <qchar.h>
#include <qcontainerfwd.h>
#include <qlist.h>
#include <qmap.h>
#include <qminmax.h>
#include <qnamespace.h>
#include <qstring.h>
#include <qswap.h>
#include <qtypeinfo.h>
#include <qtypes.h>
#include <stdint.h>
#include <stdio.h>
#include <strings.h>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <string>
#include <tuple>
#include <algorithm>
#include <expected>

#include "DC/dcstdio.h"
#include "DC/structs.h" // MAX_STRING_LENGTH
#include "DC/character.h"
#include "DC/interp.h"
#include "DC/fight.h"
#include "DC/spells.h" // ETHERAL consts
#include "DC/mobile.h"
#include "DC/connect.h" // Connection
#include "DC/room.h"
#include "DC/act.h"
#include "DC/returnvals.h"
#include "DC/terminal.h"
#include "DC/CommandStack.h"
#include "DC/DC.h"
#include "DC/Timer.h"
#include "DC/memory.h"
#include "DC/punish.h"
#include "DC/Command.h"
#include "DC/Index.h"
#include "DC/affect.h"
#include "DC/common.h"
#include "DC/levels.h"
#include "DC/obj.h"

#define SKILL_HIDE 337

int clan_guard(CharacterPtr ch, ObjectPtr obj, cmd_t cmd, const char *arg, CharacterPtr owner);
int check_ethereal_focus(CharacterPtr ch, int trigger_type); // class/cl_mage.cpp
const char *fillwords[] =
    {
        "in",
        "from",
        "with",
        "the",
        "on",
        "at",
        "to",
        "\n"};

int do_motd(CharacterPtr ch, const char *arg, cmd_t cmd)
{
  extern char motd[];

  page_string(ch->desc, motd, 1);
  return ReturnValue::eSUCCESS;
}

int do_imotd(CharacterPtr ch, const char *arg, cmd_t cmd)
{
  extern char imotd[];

  page_string(ch->desc, imotd, 1);
  return ReturnValue::eSUCCESS;
}

class LogCommand
{
  bool logged_{};
  CharacterPtr ch_{};
  QString command_{};
  command_return_t rc_{};
  QString rc_reason_{};
  Timer command_duration_{};

public:
  explicit LogCommand(QString command, CharacterPtr ch) : command_(command), ch_(ch)
  {
    if (ch_ && ch_->isPlayer() &&
        (isSet(ch_->player->punish, PUNISH_LOG) ||
         ch_->getLevel() >= 100 ||
         (ch_->player->multi && !DC::getInstance()->cf.allow_multi)))
    {
      command_duration_.start();
      logentry(QStringLiteral("ch=%1 in=%2 cmd=\"%3\"").arg(ch_->getName()).arg(QString::number(ch_->in_room)).arg(command_), 110, DC::LogChannel::LOG_PLAYER, ch_);
      logged_ = true;
    }
  }

  ~LogCommand()
  {
    if (logged_)
    {
      command_duration_.stop();
      auto timediff = ((command_duration_.getDiff().tv_sec * 1000000.0) + command_duration_.getDiff().tv_usec) / 1000000.0;
      auto timediffStr = QString::number(timediff, 'f');
      logentry(QStringLiteral("ch=%1 in=%2 cmd=\"%3\" rc=%4 reason=\"%5\" duration=%6").arg(ch_->getName()).arg(QString::number(ch_->in_room)).arg(command_).arg(QString::number(rc_)).arg(rc_reason_).arg(timediffStr), IMPLEMENTOR, DC::LogChannel::LOG_PLAYER, ch_);
    }
  }

  command_return_t setReturn(command_return_t rc, QString rc_reason)
  {
    rc_ = rc;
    rc_reason_ = rc_reason;
    return rc_;
  }
};

command_return_t Character::command_interpreter(QString pcomm, bool procced)
{
  CommandStack cstack;
  LogCommand logcmd{pcomm, this};

  if (cstack.isOverflow() == true)
  {
    // Prevent errors from showing up multiple times per loop
    if (cstack.getOverflowCount() < 2)
    {
      logentry(QStringLiteral("Command stack exceeded. depth: %1, max_depth: %2, name: %3, cmd: %4").arg(cstack.getDepth()).arg(cstack.getMax()).arg(getName()).arg(pcomm), IMMORTAL, DC::LogChannel::LOG_BUG);
    }
    return logcmd.setReturn(ReturnValue::eFAILURE, "cstack exceeded");
  }

  int retval{};
  QString buf;

  // Implement freeze command.
  if (isPlayer() && isSet(player->punish, PUNISH_FREEZE) && pcomm != "quit")
  {
    sendln("You've been frozen by an immortal.");
    return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("frozen"));
  }

  if (IS_AFFECTED(this, AFF_PRIMAL_FURY) && pcomm != "quit")
  {
    sendln("Your primal fury prevents this.");
    return logcmd.setReturn(ReturnValue::eFAILURE, "primal fury");
  }

  // Berserk checks
  if (isSet(combat, COMBAT_BERSERK))
  {
    if (fighting)
    {
      auto berserk_words = pcomm.split(' ', Qt::SkipEmptyParts);
      auto berserk_command = DC::getInstance()->CMD_.find(berserk_words.value(0).toLower());
      if (!berserk_command.has_value() ||
          (berserk_command->getName() != u"crazedassault"_s &&
           (berserk_command->getName() != u"innate"_s || berserk_words.value(1).compare(u"bloodlust"_s, Qt::CaseInsensitive) != 0)))
      {
        sendln("You've gone BERSERK! Beat them down, Beat them!! Rrrrrraaaaaagghh!!");
        return logcmd.setReturn(ReturnValue::eFAILURE, "berserk");
      }
    }
    else
    {
      REMOVE_BIT(combat, COMBAT_BERSERK);
      act("$n settles down.", this, 0, 0, TO_ROOM, 0);
      act("You settle down.", this, 0, 0, TO_CHAR, 0);
      GET_AC(this) -= 30;
    }
  }

  // Strip initial spaces OR tab characters and parse command word.
  // Translate to lower case.  We need to translate tabs for the MOBProgs to work
  if (desc == nullptr || !desc->isEditing())
  {
    pcomm = pcomm.trimmed();
  }

  // MOBprogram commands weeded out
  if (desc && pcomm.startsWith("mp", Qt::CaseInsensitive))
  {
    sendln("Huh?");
    return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("mp command with descriptor"));
  }

  auto pcomm_list = pcomm.split(' ');
  auto command = pcomm_list.value(0).toLower();
  pcomm_list.pop_front();
  auto command_arguments = pcomm_list.join(' ');
  if (command_arguments.length() > MAX_STRING_LENGTH - 192)
  {
    logmisc(u"input by %1 size %2 exceeds %3"_s.arg(name_).arg(command_arguments.length()).arg(MAX_STRING_LENGTH - 192));
    command_arguments.truncate(MAX_STRING_LENGTH - 192);
    qsizetype trailing_dollars = 0;
    while (trailing_dollars < command_arguments.length() && command_arguments[command_arguments.length() - 1 - trailing_dollars] == '$')
    {
      trailing_dollars++;
    }
    if (trailing_dollars % 2)
    {
      command_arguments.chop(1);
    }
  }

  if (command.isEmpty())
  {
    return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("empty"));
  }

  // if we got this far, we're going to play with the command, so put
  // it into the debugging globals
  DC::getInstance()->last_processed_cmd = pcomm;
  DC::getInstance()->last_char_name = getName();
  DC::getInstance()->last_char_room = in_room;

  if (!pcomm.isEmpty())
  {
    retval = oprog_command_trigger(command, command_arguments);
    if (SOMEONE_DIED(retval))
      return logcmd.setReturn(retval, QStringLiteral("someone died"));
    if (isSet(retval, ReturnValue::eEXTRA_VALUE))
      return logcmd.setReturn(retval, QStringLiteral("ReturnValue::eEXTRA_VALUE"));
  }

  auto found = DC::getInstance()->CMD_.find(command);
  if (found.has_value())
  {
    if (getLevel() >= found->getMinimumLevel() && (found->getFunction1() != nullptr || found->getFunction2() != nullptr || found->getFunction3() != nullptr))
    {
      if (found->getMinimumLevel() == GIFTED_COMMAND)
      {

        // search DC::bestowable_god_commands for the command skill number to lookup with has_skill
        int command_skill = 0;
        for (int i = 0; DC::bestowable_god_commands[i].num != -1; i++)
        {
          if (DC::bestowable_god_commands[i].name == found->getName())
          {
            command_skill = DC::bestowable_god_commands[i].num;
            break;
          }
        }

        if (command_skill == 0)
        {
          sendln("Huh?");
          auto str = QStringLiteral("command_interpreter: Unable to find command [%1].").arg(found->getName());
          logbug(str);
          return logcmd.setReturn(ReturnValue::eFAILURE, str);
        }
        else if (this->isNonPlayer())
        {
          sendln("Huh?");
          return logcmd.setReturn(ReturnValue::eFAILURE, "NPC attempting bestowed cmd");
        }
        else if (!has_skill(command_skill))
        {
          sendln("Huh?");
          return logcmd.setReturn(ReturnValue::eFAILURE, "does not have bestowed cmd");
        }
      }

      // Paralysis stops everything but ...
      if (IS_AFFECTED(this, AFF_PARALYSIS) &&
          found->getNumber() != cmd_t::GTELL && // gtell
          found->getNumber() != cmd_t::CTELL    // ctell
      )
      {
        sendln("You've been paralyzed and are unable to move.");
        return logcmd.setReturn(ReturnValue::eFAILURE, "paralyzed");
      }
      // Character not in position for command?
      if (GET_POS(this) == position_t::FIGHTING && !this->fighting)
      {
        setStanding();
      }
      // fix for thin air thing
      if (GET_POS(this) < found->getMinimumPosition())
      {
        auto minimum_position_str = QString::number(static_cast<uint_fast8_t>(found->getMinimumPosition()));
        switch (GET_POS(this))
        {
        case position_t::DEAD:
          this->sendln("Lie still; you are DEAD.");
          return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("dead < %1").arg(minimum_position_str));
          break;
        case position_t::STUNNED:
          this->sendln("You are too stunned to do that.");
          return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("stunned < %1").arg(minimum_position_str));
          break;
        case position_t::SLEEPING:
          this->sendln("In your dreams, or what?");
          return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("sleeping < %1").arg(minimum_position_str));
          break;
        case position_t::RESTING:
          this->sendln("Nah... You feel too relaxed...");
          return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("resting < %1").arg(minimum_position_str));
          break;
        case position_t::SITTING:
          this->sendln("Maybe you should stand up first?");
          return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("sitting < %1").arg(minimum_position_str));
          break;
        case position_t::FIGHTING:
          this->sendln("No way!  You are still fighting!");
          return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("fighting < %1").arg(minimum_position_str));
          break;
        case position_t::STANDING:
          break;
        }
        return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("wrong position for cmd < %1").arg(minimum_position_str));
      }

      // charmies can only use charmie "ok" commands
      if (!procced) // Charmed mobs can still use their procs.
      {
        if ((IS_AFFECTED(this, AFF_FAMILIAR) || IS_AFFECTED(this, AFF_CHARM)) && !found->isCharmieAllowed())
        {
          retval = do_say("I'm sorry master, I cannot do that.");
          return logcmd.setReturn(retval, QStringLiteral("familiar/charmie not allowed"));
        }
      }

      if (this->isNonPlayer() && this->desc && this->desc->original_character && this->desc->original_character->getLevel() <= DC::MAX_MORTAL_LEVEL && !found->isCharmieAllowed())
      {
        this->sendln("The spirit cannot perform that action.");
        return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("spirit not allowed"));
      }
      /*
      if (IS_AFFECTED(this, AFF_HIDE)) {
        if (found->toggle_hide == 0) {
          REMBIT(this->affected_by, AFF_HIDE);
          sprintf(buf, "You emerge from your hidden position...\n");
          act(buf, this, 0, 0, TO_CHAR, 0);
          }
        if ((found->toggle_hide > 1) && (number(1, this->has_skill( SKILL_HIDE)) < found->toggle_hide)) {
          REMBIT(this->affected_by, AFF_HIDE);
          sprintf(buf, "Your movements disrupt your attempt to remain hidden...\n");
          act(buf, this, 0, 0, TO_CHAR, 0);
          }
        }
      */

      if (!can_use_command(found->getNumber()))
      {
        this->sendln("You are still recovering from your last attempt.");
        return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("still recovering"));
      }

      // We're going to execute, check for usable special proc.
      retval = special(command_arguments, found->getNumber());

      QString retval_description;
      if (isSet(retval, ReturnValue::eSUCCESS))
      {
        retval_description = QStringLiteral("ReturnValue::eSUCCESS");
      }

      if (isSet(retval, ReturnValue::eCH_DIED))
      {
        if (!retval_description.isEmpty())
        {
          retval_description += QStringLiteral(" ");
        }
        retval_description += QStringLiteral("ReturnValue::eSUCCESS");
      }

      if (!retval_description.isEmpty())
      {
        return logcmd.setReturn(retval, retval_description);
      }

      switch (found->getType())
      {
      case CommandType::players_only:
        if (player == nullptr)
        {
          return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("player only"));
        }
        break;

      case CommandType::non_players_only:
        if (mobdata == nullptr)
        {
          return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("NPC only"));
        }
        break;

      case CommandType::immortals_only:
        if (!isImmortalPlayer())
        {
          return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("immortals only"));
        }

        break;

      case CommandType::implementors_only:
        if (player == nullptr || getLevel() < IMPLEMENTOR)
        {
          return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("implementor only"));
        }
        break;

      default:
        break;
      }

      if (found->getFunction1() && command_arguments.length() > MAX_STRING_LENGTH - 81)
      {
        logmisc(u"input buffer by %1 size %2 exceeds %3"_s.arg(name_).arg(command_arguments.length()).arg(MAX_STRING_LENGTH - 81));
        command_arguments.truncate(MAX_STRING_LENGTH - 81);
      }

      // Normal dispatch
      if (found->getFunction1())
      {
        command_arguments.truncate(MAX_INPUT_LENGTH - 1);
        auto c = strdup(qPrintable(command_arguments));
        retval = (*(found->getFunction1()))(this, c, found->getNumber());
        free(c);
      }
      else if (found->getFunction2())
      {
        retval = (*(found->getFunction2()))(this, command_arguments.toStdString(), found->getNumber());
      }
      else if (found->getFunction3())
      {
        QString command = command_arguments.trimmed();
        QStringList arguments;

        // This code splits command by spaces and doublequotes
        while (command.count('"') > 1)
        {
          qsizetype section_start, first_quote;
          first_quote = command.indexOf('"');

          // Find section start is the location of the character after a space next to first double quote
          section_start = command.sliced(0, first_quote + 1).lastIndexOf(' ') + 1;
          if (section_start == -1)
          {
            section_start = first_quote;
          }
          QString before_quotes = command.sliced(0, section_start);

          auto second_quote = command.indexOf('"', first_quote + 1);
          QString quoted = command.sliced(section_start, second_quote - section_start + 1);
          arguments.append(before_quotes.split(' ', Qt::SkipEmptyParts));
          arguments.append(quoted);
          command = command.remove(0, second_quote + 1);
        }

        arguments.append(command.split(' ', Qt::SkipEmptyParts));

        retval = (*this.*(found->getFunction3()))(arguments, found->getNumber());
      }

      // Next bit for the DUI client, they needed it.
      if (!SOMEONE_DIED(retval) && !selfpurge)
      {
        send(fmt::format("{}{}", BOLD, NTEXT));
      }

      return logcmd.setReturn(retval, QStringLiteral(""));
    }
  } // end if((found = find_cmd_in_radix(pcomm)))

  // If we're at this point, Paralyze stops everything so get out.
  if (IS_AFFECTED(this, AFF_PARALYSIS))
  {
    this->sendln("You've been paralyzed and are unable to move.");
    return logcmd.setReturn(ReturnValue::eFAILURE, QStringLiteral("paralyzed"));
  }
  // Check social table
  if ((retval = this->check_social(pcomm)))
  {
    if (SOCIAL_true_WITH_NOISE == retval)
      return check_ethereal_focus(this, ETHEREAL_FOCUS_TRIGGER_SOCIAL);
    else
      return logcmd.setReturn(ReturnValue::eSUCCESS, QStringLiteral("ReturnValue::eSUCCESS"));
  }

  // Unknown command (or char too low level)
  this->sendln("Huh?");
  return logcmd.setReturn(ReturnValue::eSUCCESS, QStringLiteral("ReturnValue::eSUCCESS"));
}

int old_search_block(const char *arg, const char **list, bool exact)
{
  if (arg == nullptr)
  {
    return -1;
  }

  int i = 0;
  int l = strlen(arg);

  if (exact)
  {
    for (i = 0; **(list + i) != '\n'; i++)
      if (!strcasecmp(arg, *(list + i)))
        return (i);
  }
  else
  {
    if (!l)
      // Avoid "" to match the first available std::string
      l = 1;
    for (i = 0; **(list + i) != '\n'; i++)
      if (!strncasecmp(arg, *(list + i), l))
        return (i);
  }

  return (-1);
}

qsizetype old_search_block(QString arg, QStringList list, bool exact)
{
  if (arg.isEmpty())
    return -1;

  if (exact)
  {
    for (qsizetype i = 0; i < list.size(); ++i)
      if (!arg.compare(list[i], Qt::CaseInsensitive))
        return i;
  }
  else
  {
    for (qsizetype i = 0; i < list.size(); ++i)
      if (!arg.compare(list[i].first(arg.size()), Qt::CaseInsensitive))
        return i;
  }

  return -1;
}

int old_search_block(const char *arg, const QStringList list, bool exact)
{
  if (arg == nullptr)
  {
    return -1;
  }

  int i = 0;
  int l = strlen(arg);

  if (exact)
  {
    for (i = 0; i < list.length(); i++)
      if (!strcasecmp(arg, list.value(i).toStdString().c_str()))
        return (i);
  }
  else
  {
    if (!l)
      // Avoid "" to match the first available std::string
      l = 1;
    for (i = 0; list.length(); i++)
      if (!strncasecmp(arg, list.value(i).toStdString().c_str(), l))
        return (i);
  }

  return (-1);
}

int search_block(const char *orig_arg, const char **list, bool exact)
{
  int i;

  std::string needle = std::string(orig_arg);

  // Make into lower case and get length of std::string
  transform(needle.begin(), needle.end(), needle.begin(), ::tolower);

  if (exact)
  {
    for (i = 0; **(list + i) != '\n'; i++)
    {
      std::string haystack = *(list + i);
      if (needle == haystack)
      {
        return (i);
      }
    }
  }
  else
  {
    for (i = 0; **(list + i) != '\n'; i++)
    {
      std::string haystack = *(list + i);
      if (haystack.size() == 0 && needle.size() == 0)
      {
        return i;
      }

      if (needle.size() > 0 && haystack.compare(0, needle.size(), needle) == 0)
      {
        return i;
      }
    }
  }

  return (-1);
}

int search_block(QString needle, QStringList list, bool exact)
{
  needle = needle.toLower();

  if (exact)
  {
    for (auto i = 0; i < list.size(); i++)
    {
      auto haystack = list[i];
      if (needle == haystack)
      {
        return (i);
      }
    }
  }
  else
  {
    for (auto i = 0; i < list.size(); i++)
    {
      auto haystack = list[i];
      if (haystack.isEmpty() && needle.isEmpty())
      {
        return i;
      }

      if (!needle.isEmpty() && haystack.startsWith(needle))
      {
        return i;
      }
    }
  }

  return -1;
}

int search_blocknolow(char *arg, const char **list, bool exact)
{
  int i;
  unsigned int l = strlen(arg);

  if (exact)
  {
    for (i = 0; **(list + i) != '\n'; i++)
      if (!strcmp(arg, *(list + i)))
        return (i);
  }
  else
  {
    if (!l)
      // Avoid "" to match the first available std::string
      l = 1;
    for (i = 0; **(list + i) != '\n'; i++)
      if (!strncmp(arg, *(list + i), l))
        return (i);
  }

  return (-1);
}

int do_boss(CharacterPtr ch, const char *arg, cmd_t cmd)
{
  char buf[200];
  int x;

  for (x = 0; x <= 60; x++)
  {
    sprintf(buf, "NUMBER-CRUNCHER: %d crunched to %d converted to black"
                 "/white tree node %d\n",
            x, 50 - x, x + x);
    ch->send(buf);
  }

  return ReturnValue::eSUCCESS;
}

int old_search_block(const char *argument, int begin, int length, const QStringList list, int mode)
{
  int guess, found, search;

  // If the word contains 0 letters, a match is already found
  found = (length < 1);
  guess = 0;

  // Search for a match
  if (mode)
    while (!found && *(list.value(guess).toStdString().c_str()) != '\n')
    {
      found = ((unsigned)length == strlen(list.value(guess).toStdString().c_str()));
      for (search = 0; search < length && found; search++)
      {
        found = (*(argument + begin + search) == *(list.value(guess).toStdString().c_str() + search));
      }
      guess++;
    }
  else
  {
    while (!found && *(list.value(guess).toStdString().c_str()) != '\n')
    {
      found = 1;
      for (search = 0; (search < length && found); search++)
      {
        found = (*(argument + begin + search) == *(list.value(guess).toStdString().c_str() + search));
      }
      guess++;
    }
  }

  return (found ? guess : -1);
}

int old_search_block(const char *argument, int begin, int length, const char **list, int mode)
{
  int guess, found, search;

  // If the word contains 0 letters, a match is already found
  found = (length < 1);
  guess = 0;

  // Search for a match
  if (mode)
    while (!found && *(list[guess]) != '\n')
    {
      found = ((unsigned)length == strlen(list[guess]));
      for (search = 0; search < length && found; search++)
      {
        found = (*(argument + begin + search) == *(list[guess] + search));
      }
      guess++;
    }
  else
  {
    while (!found && *(list[guess]) != '\n')
    {
      found = 1;
      for (search = 0; (search < length && found); search++)
      {
        found = (*(argument + begin + search) == *(list[guess] + search));
      }
      guess++;
    }
  }

  return (found ? guess : -1);
}

void argument_interpreter(const char *argument, char *first_arg, char *second_arg)
{
  int look_at, begin;

  begin = 0;

  do
  {
    /* Find first non blank */
    for (; *(argument + begin) == ' '; begin++)
      ;
    /* Find length of first word */
    for (look_at = 0; *(argument + begin + look_at) > ' '; look_at++)
      /* Make all letters lower case, and copy them to first_arg */
      *(first_arg + look_at) = LOWER(*(argument + begin + look_at));
    *(first_arg + look_at) = '\0';
    begin += look_at;
  } while (fill_word(first_arg));

  do
  {
    /* Find first non blank */
    for (; *(argument + begin) == ' '; begin++)
      ;
    /* Find length of first word */
    for (look_at = 0; *(argument + begin + look_at) > ' '; look_at++)
      /* Make all letters lower case, and copy them to second_arg */
      *(second_arg + look_at) = LOWER(*(argument + begin + look_at));
    *(second_arg + look_at) = '\0';
    begin += look_at;
  } while (fill_word(second_arg));
}

// If the std::string is ALL numbers, return true
// If there is a non-numeric in std::string, return false
bool is_number(const char *str)
{
  int look_at;

  if (*str == '\0')
    return false;

  for (look_at = 0; *(str + look_at) != '\0'; look_at++)
    if ((*(str + look_at) < '0') || (*(str + look_at) > '9'))
      return false;

  return false;
}

bool is_number(QString str)
{
  bool ok = false;
  str.toLongLong(&ok);
  if (ok)
  {
    return true;
  }

  str.toULongLong(&ok);
  if (ok)
  {
    return true;
  }

  return false;
}

// Multiline arguments, used for mobprogs
char *one_argument_long(char *argument, char *first_arg)
{
  if (!argument)
  {
    if (first_arg)
      *first_arg = {};
    return {};
  }

  int begin, look_at;
  bool end = false;
  begin = 0;

  /* Find first non blank */
  for (; isspace(*(argument + begin)); begin++)
    ;
  if (*(argument + begin) == '{')
  {
    end = true;
    begin++;
  }

  if (*(argument + begin) == '{')
  {
    end = true;
    begin++;
  }
  /* Find length of first word */
  for (look_at = 0;; look_at++)
    if (!end && *(argument + begin + look_at) <= ' ')
      break;
    else if (end && (*(argument + begin + look_at) == '}' || *(argument + begin + look_at) == '\0'))
    {
      begin++;
      break;
    }
    else
    {
      if (!end)
        *(first_arg + look_at) = LOWER(*(argument + begin + look_at));
      else
        *(first_arg + look_at) = *(argument + begin + look_at);
    }

  /* Make all letters lower case, and copy them to first_arg */
  *(first_arg + look_at) = '\0';
  begin += look_at;

  return argument + begin;
}

const char *one_argument_long(const char *argument, char *first_arg)
{
  int begin, look_at;
  bool end = false;
  begin = 0;

  /* Find first non blank */
  for (; isspace(*(argument + begin)); begin++)
    ;
  if (*(argument + begin) == '{')
  {
    end = true;
    begin++;
  }

  if (*(argument + begin) == '{')
  {
    end = true;
    begin++;
  }
  /* Find length of first word */
  for (look_at = 0;; look_at++)
    if (!end && *(argument + begin + look_at) <= ' ')
      break;
    else if (end && (*(argument + begin + look_at) == '}' || *(argument + begin + look_at) == '\0'))
    {
      begin++;
      break;
    }
    else
    {
      if (!end)
        *(first_arg + look_at) = LOWER(*(argument + begin + look_at));
      else
        *(first_arg + look_at) = *(argument + begin + look_at);
    }

  /* Make all letters lower case, and copy them to first_arg */
  *(first_arg + look_at) = '\0';
  begin += look_at;

  return argument + begin;
}

/* find the first sub-argument of a string, return pointer to first char in
   primary argument, following the sub-arg                      */
char *one_argument(char *argument, char *first_arg)
{
  return one_argument_long(argument, first_arg);
  int begin, look_at;

  begin = 0;

  do
  {
    /* Find first non blank */
    for (; isspace(*(argument + begin)); begin++)
      ;
    /* Find length of first word */
    for (look_at = 0; *(argument + begin + look_at) > ' '; look_at++)
      /* Make all letters lower case, and copy them to first_arg */
      *(first_arg + look_at) = LOWER(*(argument + begin + look_at));
    *(first_arg + look_at) = '\0';
    begin += look_at;
  } while (fill_word(first_arg));

  return (argument + begin);
}

QString one_argument(QString argument, QString *first_arg)
{
  if (!first_arg)
    return argument;

  auto arguments = argument.trimmed().split(' ');
  *first_arg = arguments.value(0);
  arguments.removeFirst();
  return arguments.join(' ');
}

const char *one_argument(const char *argument, char *first_arg)
{
  return one_argument_long(argument, first_arg);
}

int fill_wordnolow(char *argument)
{
  return (search_blocknolow(argument, fillwords, true) >= 0);
}

char *one_argumentnolow(char *argument, char *first_arg)
{
  int begin, look_at;
  begin = 0;

  do
  {
    /* Find first non blank */
    for (; isspace(*(argument + begin)); begin++)
      ;
    /* Find length of first word */
    for (look_at = 0; *(argument + begin + look_at) > ' '; look_at++)
      /* copy to first_arg */
      *(first_arg + look_at) = *(argument + begin + look_at);
    *(first_arg + look_at) = '\0';
    begin += look_at;
  } while (fill_wordnolow(first_arg));

  return (argument + begin);
}

int fill_word(char *argument)
{
  return (search_block(argument, fillwords, true) >= 0);
}

void automail(char *name)
{
  FILEPtr blah;
  char buf[100];

  blah = dc_fopen("../lib/whassup.txt", "w");
  dc_fprintf(blah, "%s", name);
  sprintf(buf, "mail void@dcastle.org < ../lib/whassup.txt");
  system(buf);
}

bool is_abbrev(const std::string &aabrev, const std::string &word)
{
  if (aabrev.empty())
  {
    return false;
  }

  return equal(aabrev.begin(), aabrev.end(), word.begin(),
               [](char a, char w)
               {
                 return tolower(a) == tolower(w);
               });
}

bool is_abbrev(QString aabrev, QString word)
{
  if (aabrev.isEmpty())
  {
    return false;
  }

  return word.startsWith(aabrev, Qt::CaseInsensitive);
}

/* determine if a given std::string is an abbreviation of another */
bool is_abbrev(const char *arg1, const char *arg2) /* arg1 is short, arg2 is long */
{
  if (!*arg1)
    return false;

  for (; *arg1; arg1++, arg2++)
    if (LOWER(*arg1) != LOWER(*arg2))
      return false;

  return true;
}

std::string ltrim(std::string str)
{
  // remove leading spaces
  try
  {
    auto first_non_space = str.find_first_not_of(' ');
    if (first_non_space != str.npos)
    {
      str.erase(0, first_non_space);
    }
    else
    {
      str.clear();
    }
  }
  catch (...)
  {
  }

  return str;
}

std::string rtrim(std::string str)
{
  // remove leading spaces
  try
  {
    auto last_non_space = str.find_last_not_of(' ');
    if (last_non_space != str.npos)
    {
      str.erase(last_non_space + 1, str.length() + 1);
    }
    else
    {
      str.clear();
    }
  }
  catch (...)
  {
  }

  return str;
}

std::tuple<QString, QString> half_chop(QStringList namelist)
{
  if (namelist.isEmpty())
  {
    return std::tuple<QString, QString>(QString(), QString());
  }

  QString arg1 = namelist.at(0);
  namelist.pop_front();
  QString remainder = namelist.join(' ').trimmed();

  return std::tuple<QString, QString>(arg1, remainder);
}

std::tuple<QString, QString> half_chop(QString arguments, const char token)
{
  QStringList namelist = arguments.trimmed().split(token);

  if (namelist.isEmpty())
  {
    return std::tuple<QString, QString>(QString(), QString());
  }

  QString arg1 = namelist.at(0);
  namelist.pop_front();
  QString remainder = namelist.join(' ').trimmed();

  return std::tuple<QString, QString>(arg1, remainder);
}

std::tuple<std::string, std::string> half_chop(std::string arguments, const char token)
{
  arguments = ltrim(arguments);

  auto space_after_arg1 = arguments.find_first_of(token);
  auto arg1 = arguments.substr(0, space_after_arg1);

  // remove arg1 from arguments
  arguments.erase(0, space_after_arg1);

  arguments = ltrim(arguments);

  return std::tuple<std::string, std::string>(arg1, arguments);
}

std::tuple<std::string, std::string> half_chop(const char *c_arg, const char token)
{
  std::string arguments;
  if (c_arg)
  {
    arguments = c_arg;
  }

  return half_chop(arguments, token);
}

std::tuple<std::string, std::string> last_argument(std::string arguments)
{
  try
  {
    // remove leading spaces
    auto first_non_space = arguments.find_first_not_of(' ');
    arguments.erase(0, first_non_space);

    // remove trailing spaces
    auto last_non_space = arguments.find_last_not_of(' ');
    arguments.erase(last_non_space + 1, arguments.length() + 1);

    auto space_after_last_arg = arguments.find_last_of(' ');
    auto last_arg = arguments.substr(space_after_last_arg + 1, arguments.length() + 1);

    arguments.erase(space_after_last_arg, arguments.length() + 1);

    // remove trailing spaces
    last_non_space = arguments.find_last_not_of(' ');
    arguments.erase(last_non_space + 1, arguments.length() + 1);

    return std::tuple<std::string, std::string>(last_arg, arguments);
  }
  catch (...)
  {
    logf(IMMORTAL, DC::LogChannel::LOG_BUG, "Error in last_argument(%s)",
         arguments.c_str());
  }

  return std::tuple<std::string, std::string>(std::string(), std::string());
}

std::tuple<QString, QString> last_argument(QString argumentStr)
{
  auto arguments = argumentStr.trimmed().split(' ');
  if (arguments.isEmpty())
    return {};
  auto last_arg = arguments.takeLast();
  return {last_arg, arguments.join(' ').trimmed()};
}

/* return first 'word' plus trailing substring of input std::string */
void half_chop(const char *str, char *arg1, char *arg2)
{
  // strip leading whitespace from original
  for (; isspace(*str); str++)
    ;

  // copy everything up to next space
  for (; !isspace(*arg1 = *str) && *str; str++, arg1++)
    ;

  // terminate
  *arg1 = '\0';

  // strip leading whitepace
  for (; isspace(*str); str++)
    ;

  // copy rest of str to arg2
  for (; (*arg2 = *str) != '\0'; str++, arg2++)
    ;
}

/* return last 'word' plus leading substring of input str */
void chop_half(char *str, char *arg1, char *arg2)
{
  int32_t i, j;

  // skip over trailing space
  i = strlen(str) - 1;
  j = 0;
  while (isspace(str[i]))
    i--;

  // find beginning of last 'word'
  while (!isspace(str[i]))
  {
    i--;
    j++;
  }

  // copy last word to arg1
  strncpy(arg1, str + i + 1, j);
  arg1[j] = '\0';

  // skip over leading space in str
  while (isspace(*str))
  {
    str++;
    i--;
  }

  // copy str to arg2
  strncpy(arg2, str, i);

  // remove trailing space from arg2
  while (isspace(arg2[i]))
    i--;

  arg2[i] = '\0';
}

command_return_t Character::special(QString arguments, cmd_t cmd)
{
  ObjectPtr i;
  CharacterPtr k;
  int j;
  int retval;

  /* special in room? */
  if (DC::getInstance()->world[in_room].funct)
  {
    if ((retval = (*DC::getInstance()->world[in_room].funct)(this, cmd, arguments.toStdString().c_str())) != ReturnValue::eFAILURE)
      return retval;
  }

  /* special in equipment list? */
  for (j = 0; j <= (MAX_WEAR - 1); j++)
    if (equipment[j] && DC::getInstance()->obj_index.contains(this->equipment[j]->vnum_))
      if (DC::getInstance()->obj_index[this->equipment[j]->vnum_].non_combat_func)
      {
        retval = ((*DC::getInstance()->obj_index[this->equipment[j]->vnum_].non_combat_func)(this, this->equipment[j], cmd, arguments.toStdString().c_str(), this));
        if (isSet(retval, ReturnValue::eCH_DIED) || isSet(retval, ReturnValue::eSUCCESS))
          return retval;
      }

  /* special in inventory? */
  for (i = carrying; i; i = i->next_content)
    if (DC::getInstance()->obj_index.contains(i->vnum_))
      if (DC::getInstance()->obj_index[i->vnum_].non_combat_func)
      {
        retval = ((*DC::getInstance()->obj_index[i->vnum_].non_combat_func)(this, i, cmd, arguments.toStdString().c_str(), this));
        if (isSet(retval, ReturnValue::eCH_DIED) || isSet(retval, ReturnValue::eSUCCESS))
          return retval;
      }

  /* special in mobile present? */
  for (k = DC::getInstance()->world[this->in_room].people; k; k = k->next_in_room)
  {
    if (k->isNonPlayer() && DC::getInstance()->mob_index.contains(k->mobdata->vnum_) && DC::getInstance()->mob_index[k->mobdata->vnum_].mob)
    {
      if (DC::getInstance()->mob_index[k->mobdata->vnum_].mob->mobdata && DC::getInstance()->mob_index[k->mobdata->vnum_].mob->mobdata->mob_flags.type == MOB_CLAN_GUARD)
      {
        retval = clan_guard(this, 0, cmd, arguments.toStdString().c_str(), k);
        if (isSet(retval, ReturnValue::eCH_DIED) || isSet(retval, ReturnValue::eSUCCESS))
          return retval;
      }
      else if (DC::getInstance()->mob_index[k->mobdata->vnum_].non_combat_func)
      {
        retval = ((*DC::getInstance()->mob_index[k->mobdata->vnum_].non_combat_func)(this, 0, cmd, arguments.toStdString().c_str(), k));
        if (isSet(retval, ReturnValue::eCH_DIED) || isSet(retval, ReturnValue::eSUCCESS))
          return retval;
      }
    }
  }

  /* special in object present? */
  for (i = DC::getInstance()->world[this->in_room].contents; i; i = i->next_content)
    if (DC::getInstance()->obj_index.contains(i->vnum_))
      if (DC::getInstance()->obj_index[i->vnum_].non_combat_func)
      {
        retval = ((*DC::getInstance()->obj_index[i->vnum_].non_combat_func)(this, i, cmd, arguments.toStdString().c_str(), this));
        if (isSet(retval, ReturnValue::eCH_DIED) || isSet(retval, ReturnValue::eSUCCESS))
          return retval;
      }

  return ReturnValue::eFAILURE;
}

void Character::add_command_lag(cmd_t cmd, int lag)
{
  command_lag *cmdl;
#ifdef LEAK_CHECK
  cmdl = (command_lag *)
      calloc(1, sizeof(command_lag));
#else
  cmdl = (command_lag *)
      dc_alloc(1, sizeof(command_lag));
#endif
  cmdl->next = DC::getInstance()->getCommandLag();
  DC::getInstance()->setCommandLag(cmdl);
  cmdl->ch = this;
  cmdl->cmd_number = cmd;
  cmdl->lag = lag;
}

bool Character::can_use_command(cmd_t cmd)
{
  command_lag *cmdl;
  for (cmdl = DC::getInstance()->getCommandLag(); cmdl; cmdl = cmdl->next)
  {

    if (cmdl->ch == this && cmdl->cmd_number == cmd)
      return false;
  }
  return true;
}

void pulse_command_lag()
{
  command_lag *cmdl{}, *cmdlp = nullptr, *cmdlnext = {};

  for (cmdl = DC::getInstance()->getCommandLag(); cmdl; cmdl = cmdlnext)
  {
    cmdlnext = cmdl->next;
    if ((cmdl->lag--) <= 0)
    {
      if (cmdlp)
        cmdlp->next = cmdl->next;
      else
        DC::getInstance()->setCommandLag(cmdl->next);

      cmdl->ch = 0;
      dc_free(cmdl);
    }
    else
      cmdlp = cmdl;
  }
}

char *remove_trailing_spaces(char *arg)
{
  int len = strlen(arg) - 1;

  if (len < 1)
    return arg;

  for (; len > 0; len--)
  {
    if (arg[len] != ' ')
    {
      arg[len + 1] = '\0';
      return arg;
    }
  }
  return arg;
}

// The End
