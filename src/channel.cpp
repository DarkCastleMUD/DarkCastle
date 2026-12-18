/************************************************************************
| $Id: channel.cpp,v 1.28 2013/12/30 22:46:43 jhhudso Exp $
| channel.C
| Description:  All of the channel - type commands; do_say, gossip, etc..
*/

#include <fmt/format.h>
#include <qcompare.h>
#include <qchar.h>
#include <qcontainerfwd.h>
#include <qlist.h>
#include <qmap.h>
#include <qminmax.h>
#include <qstring.h>
#include <qswap.h>
#include <qtypeinfo.h>
#include <stdio.h>
#include <time.h>
#include <cctype>
#include <string>
#include <queue>
#include <tuple>
#include <QQueue>

#include "DC/structs.h"
#include "DC/room.h"
#include "DC/character.h"
#include "DC/connect.h"
#include "DC/handler.h"
#include "DC/interp.h"
#include "DC/terminal.h"
#include "DC/act.h"
#include "DC/returnvals.h"
#include "DC/obj.h"
#include "DC/punish.h"
#include "DC/DC.h"
#include "DC/Index.h"
#include "DC/affect.h"
#include "DC/comm.h"
#include "DC/common.h"
#include "DC/levels.h"

QQueue<ChannelMessage> gossip_history;
std::queue<QString> auction_history;
std::queue<QString> newbie_history;
std::queue<QString> trivia_history;

command_return_t Character::do_say(QString arguments, cmd_t cmd)
{
  return do_say(arguments.split(' '), cmd);
}

command_return_t Character::do_say(QStringList arguments, cmd_t cmd)
{
  extern bool MOBtrigger;

  if (!isNonPlayer() && isSet(player->punish, PUNISH_STUPID))
  {
    sendln("You try to speak but just look like an idiot!");
    return ReturnValue::eSUCCESS;
  }

  if (isSet(DC::getInstance()->world[in_room].room_flags, QUIET))
  {
    sendln("SHHHHHH!! Can't you see people are trying to read?");
    return ReturnValue::eSUCCESS;
  }

  for (auto tmp_obj = DC::getInstance()->world[in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
    if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
    {
      sendln("The magical silence prevents you from speaking!");
      return ReturnValue::eFAILURE;
    }

  if (arguments.isEmpty())
    sendln("Yes, but WHAT do you want to say?");
  else
  {
    if (isPlayer())
      MOBtrigger = false;

    if (IS_IMMORTAL(this))
    {
      arguments = remove_all_codes(arguments.join(' ')).split(' ');
    }

    auto buf = u"$B$7$n says '%1$B$7'$R"_s.arg(restore_color_after_reset(arguments.join(' '), u"$B$7"_s));
    act(buf, this, 0, 0, TO_ROOM, 0);

    if (isPlayer())
      MOBtrigger = false;

    buf = u"$B$7You say '%1$B$7'$R"_s.arg(restore_color_after_reset(arguments.join(' '), u"$B$7"_s));
    act(buf, this, 0, 0, TO_CHAR, 0);

    if (isPlayer())
    {
      MOBtrigger = true;
      auto retval = mprog_speech_trigger(qPrintable(arguments.join(' ')));
      if (SOMEONE_DIED(retval))
        return SWAP_CH_VICT(retval);
    }

    if (isPlayer())
    {
      MOBtrigger = true;
      auto retval = oprog_speech_trigger(qPrintable(arguments.join(' ')));
      if (SOMEONE_DIED(retval))
        return SWAP_CH_VICT(retval);
    }
  }
  return ReturnValue::eSUCCESS;
}

// Psay works like 'say', just it's directed at a person
// TODO - after this gets used alot, maybe switch speech triggers to it
command_return_t do_psay(CharacterPtr ch, std::string argument, cmd_t cmd)
{
  std::string vict = {}, message = {}, buf = {};
  CharacterPtr victim = {};
  extern bool MOBtrigger;

  if (ch->isPlayer() && isSet(ch->player->punish, PUNISH_STUPID))
  {
    ch->sendln("You try to speak but just look like an idiot!");
    return ReturnValue::eSUCCESS;
  }

  if (isSet(DC::getInstance()->world[ch->in_room].room_flags, QUIET))
  {
    ch->sendln("SHHHHHH!! Can't you see people are trying to read?");
    return ReturnValue::eSUCCESS;
  }

  ObjectPtr tmp_obj = {};
  for (tmp_obj = DC::getInstance()->world[ch->in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
    if (tmp_obj && tmp_obj->vnum_ >= 0 && DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
    {
      ch->sendln("The magical silence prevents you from speaking!");
      return ReturnValue::eFAILURE;
    }

  std::tie(vict, message) = half_chop(argument);

  if (vict.empty() || message.empty())
  {
    ch->sendln("Say what to whom?  psay <target> <message>");
    return ReturnValue::eSUCCESS;
  }

  if (!(victim = ch->get_char_room_vis(vict.c_str())))
  {
    ch->send(QStringLiteral("You see noone that goes by '%1' here.\n").arg(vict.c_str()));
    return ReturnValue::eSUCCESS;
  }

  std::string messageStr = message;
  if (IS_IMMORTAL(ch))
  {
    messageStr = remove_all_codes(messageStr);
  }

  if (ch->isPlayer())
    MOBtrigger = false;
  buf = fmt::format("$B$n says (to $N) '{}'$R", messageStr.c_str());
  act(buf, ch, 0, victim, TO_ROOM, NOTVICT);

  if (ch->isPlayer())
    MOBtrigger = false;
  buf = fmt::format("$B$n says (to $3you$7) '{}'$R", messageStr.c_str());
  act(buf, ch, 0, victim, TO_VICT, 0);

  if (ch->isPlayer())
    MOBtrigger = false;
  buf = fmt::format("$BYou say (to $N) '{}'$R", messageStr.c_str());
  act(buf, ch, 0, victim, TO_CHAR, 0);
  MOBtrigger = true;
  //   if(ch->isPlayer()) {
  //     retval = mprog_speech_trigger( message, ch );
  //     MOBtrigger = true;
  //     if(SOMEONE_DIED(retval))
  //       return SWAP_CH_VICT(retval);
  //   }

  return ReturnValue::eSUCCESS;
}

command_return_t Character::do_pray(QStringList arguments, cmd_t cmd)
{
  class Connection *i;

  if (isNonPlayer())
    return ReturnValue::eSUCCESS;

  if (arguments.isEmpty())
  {
    sendln("You must have something to tell the immortals...");
    return ReturnValue::eSUCCESS;
  }

  if (isImmortalPlayer())
  {
    sendln("Why pray? You are a god!");
    return ReturnValue::eSUCCESS;
  }

  if (!isNonPlayer() && isSet(player->punish, PUNISH_STUPID))
  {
    sendln("Duh...I'm too stupid!");
    return ReturnValue::eSUCCESS;
  }

  if (!isNonPlayer() && isSet(player->punish, PUNISH_NOPRAY))
  {
    sendln("The gods are deaf to your prayers.");
    return ReturnValue::eSUCCESS;
  }

  auto buf1 = u"\a$4$B**$R$5 %1 prays: %2 $4$B**$R\n"_s.arg(getName(), arguments.join(' '));

  for (i = DC::getInstance()->descriptor_list; i; i = i->next)
  {
    if ((i->character == nullptr) || (i->character->getLevel() <= MORTAL))
      continue;
    if (!(isSet(i->character->misc, DC::LogChannel::LOG_PRAYER)))
      continue;
    if (is_busy(i->character) || is_ignoring(i->character, this))
      continue;
    if (!i->connected)
      send_to_char(buf1, i->character);
  }
  sendln("\a\aOk.");
  WAIT_STATE(this, DC::PULSE_VIOLENCE * 2);
  return ReturnValue::eSUCCESS;
}
command_return_t Character::do_gossip(QStringList arguments, cmd_t cmd)
{
  class Connection *i;
  ObjectPtr tmp_obj;
  bool silence = false;

  if (isSet(DC::getInstance()->world[in_room].room_flags, QUIET))
  {
    sendln("SHHHHHH!! Can't you see people are trying to read?");
    return ReturnValue::eSUCCESS;
  }

  for (tmp_obj = DC::getInstance()->world[in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
    if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
    {
      sendln("The magical silence prevents you from speaking!");
      return ReturnValue::eFAILURE;
    }

  if (isNonPlayer() && master)
  {
    do_say(QStringList(u"Why don't you just do that yourself!"_s));
    return ReturnValue::eSUCCESS;
  }

  if (GET_POS(this) == position_t::SLEEPING)
  {
    sendln("You're asleep.  Dream or something....");
    return ReturnValue::eSUCCESS;
  }

  if (isPlayer())
  {
    if (!isNonPlayer() && isSet(player->punish, PUNISH_SILENCED))
    {
      send_to_char("You must have somehow offended the gods, for "
                   "you find yourself unable to!\n",
                   this);
      return ReturnValue::eSUCCESS;
    }
    if (!(isSet(misc, DC::LogChannel::CHANNEL_GOSSIP)))
    {
      sendln("You told yourself not to GOSSIP!!");
      return ReturnValue::eSUCCESS;
    }
    if (getLevel() < 3)
    {
      sendln("You must be at least 3rd level to gossip.");
      return ReturnValue::eSUCCESS;
    }
  }

  if (arguments.isEmpty())
  {
    QQueue<ChannelMessage> msgs = gossip_history;
    if (msgs.isEmpty())
    {
      sendln("There have not been any player gossips.");
      return ReturnValue::eSUCCESS;
    }
    else if (msgs.count() == 1)
      sendln(QStringLiteral("Here is the only gossip so far:"));
    else
      sendln(QStringLiteral("Here are the last %1 gossips:").arg(msgs.size()));

    while (!msgs.isEmpty())
      act(msgs.dequeue().getMessage(this), this, 0, this, TO_VICT, 0);
  }
  else
  {
    decrementMove(5);

    ChannelMessage msg(this, DC::LogChannel::CHANNEL_GOSSIP, qPrintable(arguments.join(' ')));

    gmcp_channel(this, u"gossip"_s, this, act(u"$5$BYou gossip '%1'$R"_s.arg(arguments.join(' ')), this, 0, 0, TO_CHAR, 0).str);

    if (isPlayer())
    {
      gossip_history.enqueue(msg);
      if (gossip_history.size() > 1000)
      {
        gossip_history.dequeue();
      }
    }

    for (i = DC::getInstance()->descriptor_list; i; i = i->next)
    {
      if (i->character != this && !i->connected && (isSet(i->character->misc, DC::LogChannel::CHANNEL_GOSSIP)) && !is_ignoring(i->character, this))
      {
        for (tmp_obj = DC::getInstance()->world[i->character->in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
        {
          if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
          {
            silence = true;
            break;
          }
        }

        if (!silence)
        {
          gmcp_channel(i->character, u"gossip"_s, this, act(msg.getMessage(i->character->getLevel()), this, 0, i->character, TO_VICT, 0).str);
        }
      }
    }
  }
  return ReturnValue::eSUCCESS;
}

command_return_t Character::do_auction(QStringList arguments, cmd_t cmd)
{
  class Connection *i{};
  ObjectPtr tmp_obj{};
  bool silence = false;

  if (isSet(DC::getInstance()->world[in_room].room_flags, QUIET))
  {
    send("SHHHHHH!! Can't you see people are trying to read?\n");
    return ReturnValue::eSUCCESS;
  }

  for (tmp_obj = DC::getInstance()->world[in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
    if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
    {
      send("The magical silence prevents you from speaking!\n");
      return ReturnValue::eFAILURE;
    }

  if (this->isNonPlayer() && this->master)
  {
    do_say(QStringList(u"That's okay, I'll let you do all the auctioning, master."_s));
    return ReturnValue::eSUCCESS;
  }

  if (this->isPlayer())
  {
    if (!this->isNonPlayer() && isSet(this->player->punish, PUNISH_SILENCED))
    {
      send_to_char("You must have somehow offended the gods, for "
                   "you find yourself unable to!\n",
                   this);
      return ReturnValue::eSUCCESS;
    }
    if (!(isSet(this->misc, DC::LogChannel::CHANNEL_AUCTION)))
    {
      this->sendln("You told yourself not to AUCTION!!");
      return ReturnValue::eSUCCESS;
    }
    if (level_ < 3)
    {
      this->sendln("You must be at least 3rd level to auction.");
      return ReturnValue::eSUCCESS;
    }
  }

  if (arguments.isEmpty())
  {
    std::queue<QString> tmp = auction_history;
    this->sendln("Here are the last 10 auctions:");
    while (!tmp.empty())
    {
      act(tmp.front(), this, 0, this, TO_VICT, 0);
      tmp.pop();
    }
  }
  else
  {
    decrementMove(5);

    QString buf1;
    if (this->isNonPlayer())
    {
      buf1 = QStringLiteral("$6$B%1 auctions '%2'$R").arg(GET_SHORT(this)).arg(arguments.join(' '));
    }
    else
    {
      buf1 = QStringLiteral("$6$B%1 auctions '%2'$R").arg(GET_NAME(this)).arg(arguments.join(' '));
    }

    QString buf2 = QStringLiteral("$6$BYou auction '%1'$R").arg(arguments.join(' '));
    gmcp_channel(this, u"auction"_s, this, act(buf2, this, 0, 0, TO_CHAR, 0).str);

    auction_history.push(buf1);
    if (auction_history.size() > 10)
      auction_history.pop();

    for (i = DC::getInstance()->descriptor_list; i; i = i->next)
      if (i->character != this && !i->connected &&
          (isSet(i->character->misc, DC::LogChannel::CHANNEL_AUCTION)) &&
          !is_ignoring(i->character, this))
      {
        for (tmp_obj = DC::getInstance()->world[i->character->in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
          if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
          {
            silence = true;
            break;
          }
        if (!silence)
          gmcp_channel(i->character, u"auction"_s, this, act(buf1, this, 0, i->character, TO_VICT, 0).str);
      }
  }
  return ReturnValue::eSUCCESS;
}

command_return_t Character::do_shout(QStringList arguments, cmd_t cmd)
{
  class Connection *i;
  ObjectPtr tmp_obj;
  bool silence = false;

  if (isSet(DC::getInstance()->world[in_room].room_flags, QUIET))
  {
    sendln("SHHHHHH!! Can't you see people are trying to read?");
    return ReturnValue::eSUCCESS;
  }

  for (tmp_obj = DC::getInstance()->world[in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
    if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
    {
      sendln("The magical silence prevents you from speaking!");
      return ReturnValue::eFAILURE;
    }

  if (isNonPlayer() && master)
  {
    return do_say(QStringList(u"Shouting makes my throat hoarse."_s));
  }

  if (isPlayer() && isSet(player->punish, PUNISH_SILENCED))
  {
    send_to_char("You must have somehow offended the gods, for you "
                 "find yourself unable to!\n",
                 this);
    return ReturnValue::eSUCCESS;
  }
  if (isPlayer() && !(isSet(misc, DC::LogChannel::CHANNEL_SHOUT)))
  {
    sendln("You told yourself not to SHOUT!!");
    return ReturnValue::eSUCCESS;
  }
  if (isPlayer() && getLevel() < 3)
  {
    send_to_char("Due to misuse, you must be of at least 3rd level "
                 "to shout.\n",
                 this);
    return ReturnValue::eSUCCESS;
  }

  if (arguments.isEmpty())
    sendln("What do you want to shout, dork?");

  else
  {
    auto message = arguments.join(' ');
    auto buf1 = u"$B$n shouts '%1'$R"_s.arg(message);
    gmcp_channel(this, u"shout"_s, this, act(u"$BYou shout '%1'$R"_s.arg(message), this, 0, 0, TO_CHAR, 0).str);

    for (i = DC::getInstance()->descriptor_list; i; i = i->next)
      if (i->character != this && !i->connected &&
          (DC::getInstance()->world[i->character->in_room].zone == DC::getInstance()->world[in_room].zone) &&
          (i->character->isNonPlayer() || isSet(i->character->misc, DC::LogChannel::CHANNEL_SHOUT)) &&
          !is_ignoring(i->character, this))
      {
        for (tmp_obj = DC::getInstance()->world[i->character->in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
          if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
          {
            silence = true;
            break;
          }
        if (!silence)
          gmcp_channel(i->character, u"shout"_s, this, act(buf1, this, 0, i->character, TO_VICT, 0).str);
      }
  }
  return ReturnValue::eSUCCESS;
}

command_return_t Character::do_trivia(QStringList arguments, cmd_t cmd)
{
  class Connection *i;
  ObjectPtr tmp_obj;
  bool silence = false;

  if (isSet(DC::getInstance()->world[in_room].room_flags, QUIET))
  {
    sendln("SHHHHHH!! Can't you see people are trying to read?");
    return ReturnValue::eSUCCESS;
  }

  for (tmp_obj = DC::getInstance()->world[in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
    if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
    {
      sendln("The magical silence prevents you from speaking!");
      return ReturnValue::eFAILURE;
    }

  if (isNonPlayer() && master)
  {
    return do_say("Why don't you just do that yourself!");
  }

  if (isPlayer())
  {
    if (isSet(player->punish, PUNISH_SILENCED))
    {
      send_to_char("You must have somehow offended the gods, for "
                   "you find yourself unable to!\n",
                   this);
      return ReturnValue::eSUCCESS;
    }
    if (!(isSet(misc, DC::LogChannel::CHANNEL_TRIVIA)))
    {
      sendln("You told yourself not to listen to Trivia!!");
      return ReturnValue::eSUCCESS;
    }
    if (getLevel() < 3)
    {
      send_to_char("You must be at least 3rd level to participate in "
                   "trivia.\n",
                   this);
      return ReturnValue::eSUCCESS;
    }
  }

  if (arguments.isEmpty())
  {
    {
      std::queue<QString> tmp = trivia_history;
      sendln("Here are the last 10 messages:");
      while (!tmp.empty())
      {
        act(tmp.front(), this, 0, this, TO_VICT, 0);
        tmp.pop();
      }
    }
    return ReturnValue::eSUCCESS;
  }

  decrementMove(5);

  auto message = arguments.join(' ');
  QString buf1, buf2;
  if (getLevel() >= 102)
  {
    buf1 = u"$3$BQuestion $R$3(%1)$B: '%2'$R"_s.arg(QString(GET_SHORT(this)), message);
    buf2 = u"$3$BYou ask, $R$3'%1'$R"_s.arg(message);
  }
  else
  {
    buf1 = u"$3$B%1 answers '%2'$R"_s.arg(QString(GET_SHORT(this)), message);
    buf2 = u"$3$BYou answer '%1'$R"_s.arg(message);
  }
  gmcp_channel(this, u"trivia"_s, this, act(buf2, this, 0, 0, TO_CHAR, 0).str);

  trivia_history.push(buf1);
  if (trivia_history.size() > 10)
    trivia_history.pop();

  for (i = DC::getInstance()->descriptor_list; i; i = i->next)
    if (i->character != this && !i->connected &&
        (isSet(i->character->misc, DC::LogChannel::CHANNEL_TRIVIA)) &&
        !is_ignoring(i->character, this))
    {
      for (tmp_obj = DC::getInstance()->world[i->character->in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
        if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
        {
          silence = true;
          break;
        }
      if (!silence)
        gmcp_channel(i->character, u"trivia"_s, this, act(buf1, this, 0, i->character, TO_VICT, 0).str);
    }

  return ReturnValue::eSUCCESS;
}

command_return_t Character::do_dream(QStringList arguments, cmd_t cmd)
{
  class Connection *i = {};

  if ((GET_POS(this) != position_t::SLEEPING) && (getLevel() < MIN_GOD))
  {
    sendln("How are you going to dream if you're awake?");
    return ReturnValue::eSUCCESS;
  }

  if (isNonPlayer() && master)
  {
    do_say("Why don't you just do that yourself!");
    return ReturnValue::eSUCCESS;
  }
  if (isPlayer())
    if (isSet(player->punish, PUNISH_SILENCED))
    {
      send_to_char("You must have somehow offended the gods, for "
                   "you find yourself unable to!\n",
                   this);
      return ReturnValue::eSUCCESS;
    }
  if (!(isSet(misc, DC::LogChannel::CHANNEL_DREAM)))
  {
    sendln("You told yourself not to dream!!");
    return ReturnValue::eSUCCESS;
  }

  if (getLevel() < 3)
  {
    sendln("You must be at least 3rd level to dream.");
    return ReturnValue::eSUCCESS;
  }

  auto message = arguments.join(' ');
  message.replace('$', ' ');
  for (qsizetype ctr = 0; ctr + 1 < message.size(); ctr++)
  {
    if (message[ctr] == '?' && message[ctr + 1] == '?')
    {
      message[ctr] = ' ';
    }
  }
  while (message.startsWith(' '))
  {
    message.removeFirst();
  }

  if (message.isEmpty())
    sendln("It must not have been that great!!");
  else
  {
    auto buf1 = u"$6%1 dreams '$B$1%2$R$6'$R\n"_s.arg(QString(GET_SHORT(this)), message);
    send_to_char(u"$6You dream '$B$1%1$R$6'$R\n"_s.arg(message), this);
    gmcp_channel(this, u"dream"_s, this, u"You dream '%1'"_s.arg(message));
    for (i = DC::getInstance()->descriptor_list; i; i = i->next)
    {
      if ((i->character != this) &&
          (!i->connected) &&
          !is_ignoring(i->character, this) &&
          (isSet(i->character->misc, DC::LogChannel::CHANNEL_DREAM)) &&
          ((GET_POS(i->character) == position_t::SLEEPING) ||
           (i->character->getLevel() >= MIN_GOD)))
      {
        send_to_char(buf1, i->character);
        gmcp_channel(i->character, u"dream"_s, this, buf1);
      }
    }
  }
  return ReturnValue::eSUCCESS;
}

command_return_t do_tellhistory(CharacterPtr ch, std::string argument, cmd_t cmd)
{
  if (ch == nullptr)
  {
    return ReturnValue::eFAILURE;
  }

  if (ch->isNonPlayer())
  {
    return ReturnValue::eFAILURE;
  }

  std::string arg1, remainder;
  std::tie(arg1, remainder) = half_chop(argument);

  if (arg1 == "timestamp")
  {
    QString tell_history_timestamp = ch->getSetting("tell.history.timestamp", "0");

    if (tell_history_timestamp == "0" || tell_history_timestamp.isEmpty())
    {
      ch->player->config->insert("tell.history.timestamp", "1");
      ch->send(fmt::format("tell history timestamp turned on\n"));
    }
    else if (tell_history_timestamp == "1")
    {
      ch->player->config->insert("tell.history.timestamp", "0");
      ch->send(fmt::format("tell history timestamp turned off\n"));
    }

    ch->save();
  }

  return ReturnValue::eSUCCESS;
}

command_return_t Character::do_tell(QStringList arguments, cmd_t cmd)
{
  CharacterPtr vict = {};
  QString name = {}, message = {}, buf = {}, log_buf = {};
  ObjectPtr tmp_obj = {};

  if (!this->isNonPlayer() && isSet(this->player->punish, PUNISH_NOTELL))
  {
    this->sendln("Your message didn't get through!!");
    return ReturnValue::eSUCCESS;
  }

  for (tmp_obj = DC::getInstance()->world[this->in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
    if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
    {
      this->sendln("The magical silence prevents you from speaking!");
      return ReturnValue::eFAILURE;
    }

  if (!this->isNonPlayer() && !isSet(this->misc, DC::LogChannel::CHANNEL_TELL))
  {
    this->sendln("You have tell channeled off!!");
    return ReturnValue::eSUCCESS;
  }

  name = arguments.value(0);
  if (!arguments.isEmpty())
  {
    arguments.pop_front();
  }
  message = arguments.join(' ');
  auto shown_message = restore_color_after_reset(message, u"$2$B"_s).toStdString();
  auto sender = [&]()
  { return restore_color_after_reset(PERS(this, vict), u"$2$B"_s).toStdString(); };

  if (name.isEmpty() || message.isEmpty())
  {
    if (this->player->tell_history.isEmpty())
    {
      this->sendln("You have not sent or recieved any tell messages.");
      return ReturnValue::eSUCCESS;
    }

    if (player->tell_history.isEmpty())
    {
      sendln("There have been no tell messages.");
      return ReturnValue::eSUCCESS;
    }
    else if (player->tell_history.count() == 1)
    {
      sendln("Here is the only tell message:");
    }
    else
    {
      sendln(QStringLiteral("Here are the last %1 tell messages:").arg(player->tell_history.count()));
    }
    for (const auto &c : player->tell_history)
    {
      sendln(c.getMessage(this));
    }

    return ReturnValue::eSUCCESS;
  }

  if (cmd == cmd_t::TELL_REPLY)
  {
    if (!(vict = get_active_pc(name)))
    {
      this->sendln("They seem to have left!");
      return ReturnValue::eSUCCESS;
    }
    cmd = cmd_t::DEFAULT;
  }
  else if (!(vict = get_active_pc_vis(name)))
  {
    vict = get_pc_vis(this, name);
    if ((vict != nullptr) && vict->getLevel() >= IMMORTAL)
    {
      this->sendln("That person is busy right now.");
      this->sendln("Your message has been saved.");

      buf = fmt::format("$2$B{} told you, '{}'$R\n", sender(), shown_message).c_str();
      record_msg(buf, vict);

      buf = fmt::format("$2$B{} told you, '{}'$R", sender(), shown_message).c_str();
      vict->tell_history(this, buf);

      buf = fmt::format("$2$BYou told {}, '{}'$R", GET_SHORT(vict), shown_message).c_str();
      this->tell_history(this, buf);
    }
    else
    {
      this->sendln("No-one by that name here.");
    }

    return ReturnValue::eSUCCESS;
  }

  // vict guarantted to be a PC
  // Re: Last comment. Switched immortals crash this.

  if (vict->isPlayer() && !isSet(vict->misc, DC::LogChannel::CHANNEL_TELL) && level_ <= DC::MAX_MORTAL_LEVEL)
  {
    this->sendln("The person is ignoring all tells right now.");
    return ReturnValue::eSUCCESS;
  }
  else if (vict->isPlayer() && !isSet(vict->misc, DC::LogChannel::CHANNEL_TELL))
  {
    // Immortal sent a tell to a player with NOTELL.  Allow the tell butnotify the imm.
    this->sendln("That player has tell channeled off btw...");
  }
  if (this == vict)
    this->sendln("You try to tell yourself something.");
  else if ((GET_POS(vict) == position_t::SLEEPING || isSet(DC::getInstance()->world[vict->in_room].room_flags, QUIET)) && level_ < IMMORTAL)
    act("Sorry, $E cannot hear you.", this, 0, vict, TO_CHAR, STAYHIDE);
  else
  {
    for (tmp_obj = DC::getInstance()->world[vict->in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
      if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
      {
        act("$E cannot hear you right now.", this, 0, vict, TO_CHAR, STAYHIDE);
        return ReturnValue::eSUCCESS;
      }
    if (is_ignoring(vict, this))
    {
      csendf(this, "%s is ignoring you right now.\n", GET_SHORT(vict));
      return ReturnValue::eSUCCESS;
    }
    if (is_busy(vict) && level_ >= OVERSEER)
    {
      if (vict->isNonPlayer())
      {
        buf = fmt::format("{} tells you, '{}'", sender(), shown_message).c_str();
      }
      else
      {
        buf = fmt::format("{} tells you, '{}'{}", sender(), shown_message, isSet(vict->player->toggles, Player::PLR_BEEP) ? '\a' : '\0').c_str();

        if (this->isPlayer() && vict->isPlayer())
        {
          vict->player->last_tell = GET_NAME(this);
        }
      }

      ansi_color(GREEN, vict);
      ansi_color(BOLD, vict);
      send_to_char_regardless(buf, vict);
      ansi_color(NTEXT, vict);

      buf = fmt::format("$2$B{} tells you, '{}'$R", sender(), shown_message).c_str();

      vict->tell_history(this, buf);
      gmcp_channel(vict, u"tell"_s, this, buf);

      buf = fmt::format("$2$BYou tell {}, '{}'$R", PERS(vict, this), shown_message).c_str();
      this->send(buf);
    }
    else if (!is_busy(vict) && GET_POS(vict) > position_t::SLEEPING)
    {
      if (vict->isNonPlayer())
      {
        buf = fmt::format("$2$B{} tells you, '{}'$R", sender(), shown_message).c_str();
      }
      else
      {
        buf = fmt::format("$2$B{} tells you, '{}'$R{}", sender(), shown_message, isSet(vict->player->toggles, Player::PLR_BEEP) ? '\a' : '\0').c_str();
        if (this->isPlayer() && vict->isPlayer())
          vict->player->last_tell = GET_NAME(this);
      }
      act(buf, vict, 0, 0, TO_CHAR, STAYHIDE);

      buf = fmt::format("$2$B{} tells you, '{}'$R", sender(), shown_message).c_str();
      vict->tell_history(this, buf);
      gmcp_channel(vict, u"tell"_s, this, buf);

      buf = fmt::format("$2$BYou tell {}, '{}'$R", PERS(vict, this), shown_message).c_str();
      act_return ar = act(buf, this, 0, 0, TO_CHAR, STAYHIDE);
      this->tell_history(this, ar.str);
      gmcp_channel(this, u"tell"_s, this, ar.str);

      // Log what I told a logged player under their name
      if (!vict->isNonPlayer() && isSet(vict->player->punish, PUNISH_LOG) && isPlayer())
      {
        logentry(QStringLiteral("Log %1: %2 told them: %3").arg(GET_NAME(vict)).arg(GET_NAME(this)).arg(message), IMPLEMENTOR, DC::LogChannel::LOG_PLAYER, vict);
      }
    }
    else if (!is_busy(vict) && GET_POS(vict) == position_t::SLEEPING &&
             level_ >= SERAPH)
    {
      vict->sendln("A heavenly power intrudes on your subconcious dreaming...");
      if (vict->isNonPlayer())
      {
        buf = fmt::format("{} tells you, '{}'", sender(), shown_message).c_str();
      }
      else
      {
        buf = fmt::format("{} tells you, '{}'{}", sender(), shown_message, isSet(vict->player->toggles, Player::PLR_BEEP) ? '\a' : '\0').c_str();

        if (this->isPlayer() && vict->isPlayer())
          vict->player->last_tell = GET_NAME(this);
      }
      ansi_color(GREEN, vict);
      ansi_color(BOLD, vict);
      send_to_char_regardless(buf, vict);
      ansi_color(NTEXT, vict);

      buf = fmt::format("$2$B{} tells you, '{}'$R", sender(), shown_message).c_str();
      vict->tell_history(this, buf);
      gmcp_channel(vict, u"tell"_s, this, buf);

      buf = fmt::format("$2$BYou tell {}, '{}'$R", PERS(vict, this), shown_message).c_str();
      act_return ar = act(buf, this, 0, 0, TO_CHAR, STAYHIDE);
      this->tell_history(this, ar.str);
      gmcp_channel(this, u"tell"_s, this, ar.str);

      this->sendln("They were sleeping btw...");
      // Log what I told a logged player under their name
      if (!vict->isNonPlayer() && isSet(vict->player->punish, PUNISH_LOG) && isPlayer())
      {
        logentry(QStringLiteral("Log %1: %2 told them: %3").arg(GET_NAME(vict)).arg(GET_NAME(this)).arg(message), IMPLEMENTOR, DC::LogChannel::LOG_PLAYER, vict);
      }
    }
    else
    {
      buf = fmt::format("$2$B{} can't hear anything right now.$R", GET_SHORT(vict)).c_str();
      act(buf, this, 0, 0, TO_CHAR, STAYHIDE);
    }
  }
  return ReturnValue::eSUCCESS;
}

command_return_t do_reply(CharacterPtr ch, std::string argument, cmd_t cmd)
{
  std::string buf = {};
  CharacterPtr vict = {};

  if (ch->isNonPlayer() || ch->player->last_tell.isEmpty())
  {
    ch->sendln("You have noone to reply to.");
    return ReturnValue::eSUCCESS;
  }

  ObjectPtr tmp_obj;
  for (tmp_obj = DC::getInstance()->world[ch->in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
    if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
    {
      ch->sendln("The magical silence prevents you from speaking!");
      return ReturnValue::eFAILURE;
    }

  argument = ltrim(argument);

  if (argument.empty())
  {
    ch->sendln("Reply what?");
    if ((vict = get_char(ch->player->last_tell)) && CAN_SEE(ch, vict))
    {
      ch->send(fmt::format("Last tell was from {}.\n", ch->player->last_tell.toStdString().c_str()));
    }
    else
    {
      ch->send("Last tell was from someone you cannot currently see.\n");
    }

    return ReturnValue::eSUCCESS;
  }

  buf = fmt::format("{} {}", ch->player->last_tell.toStdString().c_str(), argument);
  ch->do_tell(QString(buf.c_str()).split(' '), cmd_t::TELL_REPLY);
  return ReturnValue::eSUCCESS;
}

command_return_t Character::do_whisper(QStringList arguments, cmd_t cmd)
{
  CharacterPtr vict;

  ObjectPtr tmp_obj;
  for (tmp_obj = DC::getInstance()->world[in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
    if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
    {
      sendln("The magical silence prevents you from speaking!");
      return ReturnValue::eFAILURE;
    }

  auto name = arguments.value(0);
  auto message = arguments.mid(1).join(' ');

  if (name.isEmpty() || message.isEmpty())
    sendln("Who do you want to whisper to.. and what??");
  else if (!(vict = get_char_room_vis(name)))
    sendln("No-one by that name here..");
  else if (vict == this)
  {
    act("$n whispers quietly to $mself.", this, 0, 0, TO_ROOM, STAYHIDE);
    sendln("You can't seem to get your mouth close enough to your ear...");
  }
  else if (is_ignoring(vict, this))
  {
    sendln("They are ignoring you :(");
  }
  else
  {
    act_return ar = act(u"$1$B$n whispers to you, '%1'$R"_s.arg(message), this, 0, vict, TO_VICT, STAYHIDE);
    vict->tell_history(this, ar.str);

    ar = act(u"$1$BYou whisper to $N, '%1'$R"_s.arg(message), this, 0, vict, TO_CHAR, STAYHIDE);
    tell_history(this, ar.str);

    act("$n whispers something to $N.", this, 0, vict, TO_ROOM,
        NOTVICT | STAYHIDE);
  }
  return ReturnValue::eSUCCESS;
}

command_return_t Character::do_ask(QStringList arguments, cmd_t cmd)
{
  CharacterPtr vict;

  ObjectPtr tmp_obj;
  for (tmp_obj = DC::getInstance()->world[in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
    if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
    {
      sendln("The magical silence prevents you from speaking!");
      return ReturnValue::eFAILURE;
    }

  auto name = arguments.value(0);
  auto message = arguments.mid(1).join(' ');

  if (name.isEmpty() || message.isEmpty())
    sendln("Who do you want to ask something, and what??");
  else if (!(vict = get_char_room_vis(name)))
    sendln("No-one by that name here.");
  else if (vict == this)
  {
    act("$n quietly asks $mself a question.", this, 0, 0, TO_ROOM, 0);
    sendln("You think about it for a while...");
  }
  else if (is_ignoring(vict, this))
  {
    sendln("They are ignoring you :(");
  }
  else
  {
    act_return ar = act(u"$B$n asks you, '%1'$R"_s.arg(message), this, 0, vict, TO_VICT, 0);
    vict->tell_history(this, ar.str);

    ar = act(u"$BYou ask $N, '%1'$R"_s.arg(message), this, 0, vict, TO_CHAR, 0);
    tell_history(this, ar.str);

    act("$n asks $N a question.", this, 0, vict, TO_ROOM, NOTVICT);
  }
  return ReturnValue::eSUCCESS;
}

command_return_t Character::do_grouptell(QStringList arguments, cmd_t cmd)
{
  CharacterPtr k;
  follow_type *f;
  ObjectPtr tmp_obj;
  bool silence = false;

  if (player == nullptr)
  {
    return ReturnValue::eFAILURE;
  }

  if (arguments.isEmpty())
  {
    if (player->gtell_history.isEmpty())
    {
      sendln("No one has said anything.");
      return ReturnValue::eFAILURE;
    }

    sendln("Here are the last 10 group tells:");
    for (const auto &c : player->gtell_history)
    {
      sendln(c.message);
    }

    return ReturnValue::eSUCCESS;
  }

  for (tmp_obj = DC::getInstance()->world[in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
    if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
    {
      sendln("The magical silence prevents you from speaking!");
      return ReturnValue::eFAILURE;
    }

  if (!isNonPlayer() && isSet(player->punish, PUNISH_NOTELL))
  {
    sendln("Your message didn't get through!!");
    return ReturnValue::eSUCCESS;
  }

  if (!IS_AFFECTED(this, AFF_GROUP))
  {
    sendln("You don't have a group to talk to!");
    return ReturnValue::eSUCCESS;
  }

  auto message = arguments.join(' ');
  act_return ar = act(u"$B$1You tell the group, $7'%1'$R"_s.arg(message), this, 0, 0, TO_CHAR, STAYHIDE | ASLEEP);
  gtell_history(this, ar.str);
  gmcp_channel(this, u"gtell"_s, this, ar.str);

  if (!(k = master))
    k = this;

  auto buf = u"$B$1$n tells the group, $7'%1'$R"_s.arg(message);

  if (master)
  {
    act_return ar = act(buf, this, 0, master, TO_VICT, STAYHIDE | ASLEEP);
    gmcp_channel(master, u"gtell"_s, this, ar.str);

    if (master && master->player)
    {
      master->gtell_history(this, ar.str);
    }
  }

  for (f = k->followers; f; f = f->next)
  {
    if (IS_AFFECTED(f->follower, AFF_GROUP) && (f->follower != this))
    {
      for (tmp_obj = DC::getInstance()->world[f->follower->in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
      {
        if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
        {
          silence = true;
          break;
        }
      }
      if (!silence)
      {
        act_return ar = act(buf, this, 0, f->follower, TO_VICT, STAYHIDE | ASLEEP);
        gmcp_channel(f->follower, u"gtell"_s, this, ar.str);
        if (f->follower && f->follower->player)
        {
          f->follower->gtell_history(this, ar.str);
        }
      }
    }
  }
  return ReturnValue::eSUCCESS;
}

command_return_t Character::do_newbie(QStringList arguments, cmd_t cmd)
{
  class Connection *i;
  ObjectPtr tmp_obj;
  bool silence = false;

  if (isSet(DC::getInstance()->world[in_room].room_flags, QUIET))
  {
    sendln("SHHHHHH!! Can't you see people are trying to read?");
    return ReturnValue::eSUCCESS;
  }

  for (tmp_obj = DC::getInstance()->world[in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
    if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
    {
      sendln("The magical silence prevents you from speaking!");
      return ReturnValue::eFAILURE;
    }

  if (isNonPlayer() && master)
  {
    return do_say("Why don't you just do that yourself!");
  }

  if (isPlayer())
  {
    if (isSet(player->punish, PUNISH_SILENCED))
    {
      send_to_char("You must have somehow offended the gods, for "
                   "you find yourself unable to!\n",
                   this);
      return ReturnValue::eSUCCESS;
    }
    if (!(isSet(misc, DC::LogChannel::CHANNEL_NEWBIE)))
    {
      sendln("You told yourself not to use the newbie channel!!");
      return ReturnValue::eSUCCESS;
    }
  }

  if (arguments.isEmpty())
  {
    std::queue<QString> tmp = newbie_history;
    sendln("Here are the last 10 messages:");
    while (!tmp.empty())
    {
      act(tmp.front(), this, 0, this, TO_VICT, 0);
      tmp.pop();
    }
  }
  else
  {
    if (!decrementMove(5))
    {
      return ReturnValue::eFAILURE;
    }
    auto message = arguments.join(' ');
    auto buf1 = u"$5%1 newbies '$R$B%2$R$5'$R"_s.arg(QString(GET_SHORT(this)), message);
    gmcp_channel(this, u"newbie"_s, this, act(u"$5You newbie '$R$B%1$R$5'$R"_s.arg(message), this, 0, 0, TO_CHAR, 0).str);

    newbie_history.push(buf1);
    if (newbie_history.size() > 10)
      newbie_history.pop();

    for (i = DC::getInstance()->descriptor_list; i; i = i->next)
      if (i->character != this && !i->connected &&
          !is_ignoring(i->character, this) &&
          (isSet(i->character->misc, DC::LogChannel::CHANNEL_NEWBIE)))
      {
        for (tmp_obj = DC::getInstance()->world[i->character->in_room].contents; tmp_obj; tmp_obj = tmp_obj->next_content)
          if (DC::getInstance()->obj_index[tmp_obj->vnum_].vnum() == SILENCE_OBJ_NUMBER)
          {
            silence = true;
            break;
          }
        if (!silence)
          gmcp_channel(i->character, u"newbie"_s, this, act(buf1, this, 0, i->character, TO_VICT, 0).str);
      }
  }
  return ReturnValue::eSUCCESS;
}

void Character::tell_history(CharacterPtr ch, QString message)
{
  if (!isPlayer())
  {
    return;
  }

  ChannelMessage cm(ch, DC::LogChannel::CHANNEL_TELL, message);

  player->tell_history.enqueue(cm);
  if (player->tell_history.size() > 1000)
  {
    player->tell_history.dequeue();
  }
}

void Character::gtell_history(CharacterPtr ch, QString message)
{
  if (this->player == nullptr)
  {
    return;
  }

  communication c(ch, message);

  this->player->gtell_history.push_back(c);
  if (this->player->gtell_history.size() > 10)
  {
    this->player->gtell_history.pop_front();
  }
}

communication::communication(CharacterPtr ch, QString message)
{
  this->sender = GET_NAME(ch);
  this->sender_ispc = ch->isPlayer();
  this->message = message;
  this->timestamp = time(nullptr);
}