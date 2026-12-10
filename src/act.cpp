/************************************************************************
| act.C
| Description:  This file contains the classes and methods used to make
|  the act() function work.
*/

#include <qchar.h>
#include <qstring.h>
#include <stdint.h>
#include <string>

#include "DC/DC.h"
#include "DC/character.h"
#include "DC/comm.h"
#include "DC/room.h"
#include "DC/handler.h"
#include "DC/connect.h"
#include "DC/act.h"
#include "DC/spells.h"
#include "DC/returnvals.h"
#include "DC/affect.h"
#include "DC/common.h"
#include "DC/levels.h"

class Object;

extern bool MOBtrigger;

act_return act(QString str, CharacterPtr ch, ObjectPtr obj, void *vict_obj, int16_t destination, int16_t flags)
{
  if (ch)
    return ch->getDC()->act({.str = qPrintable(str), .ch = ch, .obj = obj, .vict_obj = vict_obj, .destination = destination, .flags = flags, .keyword = {}});
  return DC::getInstance()->act({.str = qPrintable(str), .ch = ch, .obj = obj, .vict_obj = vict_obj, .destination = destination, .flags = flags, .keyword = {}});
}

act_return act(const std::string &str, CharacterPtr ch, ObjectPtr obj, void *vict_obj, int16_t destination, int16_t flags)
{
  if (ch)
    return ch->getDC()->act({.str = str.c_str(), .ch = ch, .obj = obj, .vict_obj = vict_obj, .destination = destination, .flags = flags, .keyword = {}});
  return DC::getInstance()->act({.str = str.c_str(), .ch = ch, .obj = obj, .vict_obj = vict_obj, .destination = destination, .flags = flags, .keyword = {}});
}

act_return act(const char *str, CharacterPtr ch, ObjectPtr obj, void *vict_obj, int16_t destination, int16_t flags)
{
  if (ch)
    return ch->getDC()->act({.str = str, .ch = ch, .obj = obj, .vict_obj = vict_obj, .destination = destination, .flags = flags, .keyword = {}});
  return DC::getInstance()->act({.str = str, .ch = ch, .obj = obj, .vict_obj = vict_obj, .destination = destination, .flags = flags, .keyword = {}});
}

act_return act(const char *str, CharacterPtr ch, ObjectPtr obj, QString keyword, int16_t destination, int16_t flags)
{
  if (ch)
    return ch->getDC()->act({.str = str, .ch = ch, .obj = obj, .vict_obj = {}, .destination = destination, .flags = flags, .keyword = keyword});
  return DC::getInstance()->act({.str = str, .ch = ch, .obj = obj, .vict_obj = {}, .destination = destination, .flags = flags, .keyword = keyword});
}

act_return DC::act(act_input input)
{
  auto str = input.str;
  auto ch = input.ch;
  auto obj = input.obj;
  auto vict_obj = input.vict_obj;
  auto destination = input.destination;
  auto flags = input.flags;
  auto keyword = input.keyword;
  class Connection *i;
  int retval = 0;
  TokenList *tokens;

  send_tokens_return st_return;
  st_return.str = QString();
  st_return.retval = 0;

  act_return ar;
  ar.str = QString();
  ar.retval = 0;

  tokens = new TokenList(str);

  // This shouldn't happen
  if (ch == 0)
  {
    logentry(QStringLiteral("Error in act(), character equal to 0"), OVERSEER, DC::LogChannel::LOG_BUG);
    delete tokens;
    ar.retval = ReturnValue::eFAILURE;
    return ar;
  }

  if (
      (IS_AFFECTED(ch, AFF_HIDE) || ISSET(ch->affected_by, AFF_FOREST_MELD)) && (destination != TO_CHAR) && (destination != TO_GROUP) && !(flags & GODS) && !(flags & STAYHIDE))
  {
    REMBIT(ch->affected_by, AFF_HIDE);
    affect_from_char(ch, SPELL_FOREST_MELD);
  }

  if (destination == TO_VICT)
  {
    st_return = send_tokens(tokens, ch, obj, vict_obj, flags, (CharacterPtr)vict_obj, keyword);
    retval |= st_return.retval;
    ar.str = st_return.str;
    ar.retval = retval;
  }
  else if (destination == TO_CHAR)
  {
    if (!isSet(flags, BARDSONG) || ch->player == nullptr || !isSet(ch->player->toggles, Player::PLR_BARD_SONG))
    {
      st_return = send_tokens(tokens, ch, obj, vict_obj, flags, ch, keyword);
      retval |= st_return.retval;
      ar.str = st_return.str;
      ar.retval = retval;
    }
  }
  else if (destination == TO_ROOM || destination == TO_GROUP || destination == TO_ROOM_NOT_GROUP)
  {
    CharacterPtr tmp_char;
    CharacterPtr next_tmp_char;
    if (ch->in_room >= 1)
    {
      for (tmp_char = DC::getInstance()->world[ch->in_room].people; tmp_char; tmp_char = next_tmp_char)
      {
        next_tmp_char = tmp_char->next_in_room;
        // If they're not really playing, and no force flag, don't send
        if (tmp_char == ch)
          continue;
        if (destination == TO_GROUP && !ARE_GROUPED(tmp_char, ch))
          continue;
        if (destination == TO_ROOM_NOT_GROUP && ARE_GROUPED(tmp_char, ch))
        {
          continue;
        }
        if (tmp_char->getPosition() > position_t::SLEEPING || isSet(flags, ASLEEP))
        {
          if (!isSet(flags, BARDSONG) || tmp_char->player == nullptr || !isSet(tmp_char->player->toggles, Player::PLR_BARD_SONG))
          {
            st_return = send_tokens(tokens, ch, obj, vict_obj, flags, tmp_char, keyword);
            retval |= st_return.retval;
            ar.str = st_return.str;
            ar.retval = retval;
          }
        }
      }
    }
  }
  // TO_ZONE, TO_WORLD
  else
  {
    if (destination != TO_ZONE && destination != TO_WORLD)
    {
      logentry(QStringLiteral("Error in act(), invalid value sent as 'destination'"), OVERSEER, DC::LogChannel::LOG_BUG);
      delete tokens;
      ar.retval = ReturnValue::eFAILURE;
      return ar;
    }
    for (i = DC::getInstance()->descriptor_list; i; i = i->next)
    {
      // Dropped link or they're not really playing and no force flag, don't send.
      if (!i->character || i->character == ch)
        continue;
      if (i->character->in_room == DC::NOWHERE || ch->in_room == DC::NOWHERE)
        continue;
      if ((destination == TO_ZONE) && DC::getInstance()->world[i->character->in_room].zone != DC::getInstance()->world[ch->in_room].zone)
        continue;
      st_return = send_tokens(tokens, ch, obj, vict_obj, flags, i->character, keyword);
      retval |= st_return.retval;
      ar.str = st_return.str;
      ar.retval = retval;
    }
  }

  delete tokens;
  return ar;
}

/************************************************************************
| void send_message()
| Description:  This function just sends the message to the character,
|   with no interpretation and no checks.
*/

void send_message(QByteArray str, CharacterPtr to)
{
  if (str.isEmpty())
    return;

  if (!to)
    return;

  if (!to->desc)
    return;

  SEND_TO_Q(str, to->desc);
}

void send_message(QString str, CharacterPtr to)
{
  if (str.isEmpty())
    return;

  if (!to)
    return;

  if (!to->desc)
    return;

  SEND_TO_Q(str, to->desc);
}

void send_message(const char *str, CharacterPtr to)
{
  // This will happen when a token shouldn't be interpreted
  if (str == 0)
    return;
  if (!to)
    return;
  if (!to->desc)
    return;

  SEND_TO_Q(str, to->desc);
}

void send_message(std::string str, CharacterPtr to)
{
  return send_message(str.c_str(), to);
}

send_tokens_return DC::send_tokens(TokenList *tokens, CharacterPtr ch, ObjectPtr obj, void *vict_obj, int flags, CharacterPtr to, QString keyword)
{
  int retval = 0;
  QByteArray buf = tokens->Interpret(ch, obj, vict_obj, to, flags, keyword);

  // Uppercase first letter of sentence.
  if (!buf.isEmpty())
  {
    buf[0] = QChar(buf[0]).toUpper().toLatin1();
  }
  send_message(buf, to);

  if (MOBtrigger && buf.isEmpty() == false)
    retval |= mprog_act_trigger(buf.toStdString(), to, ch, obj, vict_obj);
  if (MOBtrigger && buf.isEmpty() == false)
    retval |= ch->oprog_act_trigger(buf);

  MOBtrigger = true;
  if (buf.isEmpty())
  {
    send_tokens_return str;
    str.str = QString();
    str.retval = retval;
    return str;
  }

  if (buf.endsWith("\n") || buf.endsWith("\n"))
  {
    if (buf.size() >= 2)
      buf = buf.chopped(2);
  }
  if (buf.endsWith("\n") || buf.endsWith(""))
  {
    if (buf.size() >= 1)
      buf = buf.chopped(1);
  }

  send_tokens_return str;
  str.str = buf;
  str.retval = retval;
  return str;
}

// The End
