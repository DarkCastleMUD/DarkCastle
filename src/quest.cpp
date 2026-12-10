/*****************************************************
one liner quest shit
*****************************************************/

#include <math.h>
#include <qcompare.h>
#include <qsharedpointer.h>
#include <qchar.h>
#include <qlist.h>
#include <qmap.h>
#include <qstring.h>
#include <qswap.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <vector>
#include <cstring>
#include <string>
#include <utility>

#include "DC/obj.h"
#include "DC/structs.h"
#include "DC/character.h"
#include "DC/returnvals.h"
#include "DC/DC.h"
#include "DC/interp.h"
#include "DC/handler.h"
#include "DC/db.h"
#include "DC/quest.h"
#include "DC/room.h"
#include "DC/inventory.h"
#include "DC/memory.h"
#include "DC/Index.h"
#include "DC/Zone.h"
#include "DC/affect.h"
#include "DC/common.h"
#include "DC/dcstdio.h"
#include "DC/levels.h"

typedef std::vector<quest_info *> quest_list_t;
quest_list_t quest_list;

const char *valid_fields[] = {
    "name",
    "level",
    "objnum",
    "objshort",
    "objlong",
    "objkey",
    "mobnum",
    "timer",
    "reward",
    "hint1",
    "hint2",
    "hint3",
    "cost",
    "brownie",
    nullptr};

extern void wear(CharacterPtr, ObjectPtr, int);

extern char *gl_item(ObjectPtr obj, int number, CharacterPtr ch, bool platinum);

int load_quests(void)
{
  FILEPtr fl;
  quest_info *quest;

  if (!(fl = dc_fopen(QUEST_FILE, "r")))
  {
    logentry(QStringLiteral("Failed to open quest file for reading!"), 0, DC::LogChannel::LOG_MISC);
    return ReturnValue::eFAILURE;
  }

  while (dc_fgetc(fl) != '$')
  {

#ifdef LEAK_CHECK
    quest = (quest_info *)calloc(1, sizeof(quest_info));
#else
    quest = (quest_info *)dc_alloc(1, sizeof(quest_info));
#endif

    quest->number = fread_int(fl, 0, 32768);
    quest->name = fread_string(fl, 1);
    quest->hint1 = fread_string(fl, 1);
    quest->hint2 = fread_string(fl, 1);
    quest->hint3 = fread_string(fl, 1);
    quest->objshort = fread_string(fl, 1);
    quest->objlong = fread_string(fl, 1);
    quest->objkey = fread_string(fl, 1);
    quest->level = fread_int(fl, 0, 32768);
    quest->objnum = fread_int(fl, 0, 32768);
    quest->mobnum = fread_int(fl, 0, 32768);
    quest->timer = fread_int(fl, 0, 32768);
    quest->reward = fread_int(fl, 0, 32768);
    quest->cost = fread_int(fl, 0, 32768);
    quest->brownie = fread_int(fl, 0, 32768);
    quest->active = false;

    quest_list.push_back(quest);
  }

  return ReturnValue::eSUCCESS;
}

int save_quests(void)
{
  FILEPtr fl;
  quest_info *quest;

  if (!(fl = dc_fopen(QUEST_FILE, "w")))
  {
    logentry(QStringLiteral("Failed to open quest file for writing!"), 0, DC::LogChannel::LOG_MISC);
    return ReturnValue::eFAILURE;
  }

  for (quest_list_t::iterator node = quest_list.begin(); node != quest_list.end(); node++)
  {
    quest = *node;
    dc_fprintf(fl, "#%d\n", quest->number);
    string_to_file(fl, quest->name);
    string_to_file(fl, quest->hint1);
    string_to_file(fl, quest->hint2);
    string_to_file(fl, quest->hint3);
    string_to_file(fl, quest->objshort);
    string_to_file(fl, quest->objlong);
    string_to_file(fl, quest->objkey);
    dc_fprintf(fl, "%d %d %d %d %d %d %d\n", quest->level, quest->objnum, quest->mobnum, quest->timer, quest->reward, quest->cost, quest->brownie);
  }

  dc_fprintf(fl, "$");

  return ReturnValue::eSUCCESS;
}

quest_info *get_quest_data(int num)
{
  quest_info *quest;
  if (!num)
    return 0;

  for (quest_list_t::iterator node = quest_list.begin(); node != quest_list.end(); node++)
  {
    quest = *node;

    if (quest->number == num)
      return quest;
  }

  return 0;
}

quest_info *get_quest_data(const char *name)
{
  if (name == nullptr || !*name)
    return 0;

  for (quest_list_t::iterator node = quest_list.begin(); node != quest_list.end(); node++)
  {
    quest_info *quest = *node;

    if (!str_nosp_cmp(name, quest->name))
      return quest;

    if (atoi(name) == 0 && name[0] != '0')
    {
      continue;
    }

    if (quest->number == atoi(name))
    {
      return quest;
    }
  }

  return 0;
}

int do_add_quest(CharacterPtr ch, const char *name)
{
  quest_info *quest; // new quest

#ifdef LEAK_CHECK
  quest = (quest_info *)calloc(1, sizeof(quest_info));
#else
  quest = (quest_info *)dc_alloc(1, sizeof(quest_info));
#endif

  quest->name = str_hsh(name);
  quest->hint1 = str_hsh(" ");
  quest->hint2 = str_hsh(" ");
  quest->hint3 = str_hsh(" ");
  quest->objshort = str_hsh("a Quest Item");
  quest->objlong = str_hsh("A quest item lies here.");
  quest->objkey = str_hsh("quest item");
  quest->level = 75;
  quest->objnum = 51;
  quest->mobnum = QUEST_MASTER;
  quest->timer = 0;
  quest->reward = 0;
  quest->active = false;
  quest->cost = 0;

  if (quest_list.empty() == true)
    quest->number = 1;
  else
    quest->number = quest_list.back()->number + 1;

  quest_list.push_back(quest);

  ch->send(QStringLiteral("Quest number %1 added.\n\n").arg(quest->number));
  show_quest_info(ch, quest->number);

  return ReturnValue::eSUCCESS;
}

void list_quests(CharacterPtr ch, int lownum, int highnum)
{
  char buffer[MAX_STRING_LENGTH];
  quest_info *quest;

  for (quest_list_t::iterator node = quest_list.begin(); node != quest_list.end(); node++)
  {
    quest = *node;

    if (quest->number <= highnum && quest->number >= lownum)
    {
      // Create a format std::string based on a space offset that takes color codes into account
      snprintf(buffer, MAX_STRING_LENGTH, "%%3d. $B$2Name:$7 %%-%zus$R Cost: %%-4d%%1s Reward: %%-4d Lvl: %%d\n", 35 + (strlen(quest->name) - nocolor_strlen(quest->name)));

      csendf(ch, buffer, quest->number, quest->name, quest->cost, quest->brownie ? "$5*$R" : "", quest->reward, quest->level);
    }
  }

  return;
}

void show_quest_info(CharacterPtr ch, int num)
{
  quest_info *quest;

  for (quest_list_t::iterator node = quest_list.begin(); node != quest_list.end(); node++)
  {
    quest = *node;

    if (quest->number == num)
    {
      csendf(ch,
             "$3Quest Info for #$R%d\n"
             "$3========================================$R\n"
             "$3Name:$R   %s\n"
             "$3Level:$R  %d\n"
             "$3Cost:$R   %d plats\n"
             "$3Brownie:$R%s\n"
             "$3Reward:$R %d qpoints\n"
             "$3Timer:$R  %d\n"
             "$3----------------------------------------$R\n"
             "$3Quest Mob Vnum:$R %d (%s)\n"
             "$3----------------------------------------$R\n"
             "$3Quest Object Vnum:$R %d\n"
             "$3Keywords:$R          %s\n"
             "$3Short description:$R %s\n"
             "$3Long description:$R  %s\n"
             "$3----------------------------------------$R\n"
             "$3Hints:$R\n"
             "$31.$R %s\n"
             "$32.$R %s\n"
             "$33.$R %s\n",
             quest->number, quest->name, quest->level, quest->cost,
             quest->brownie ? "Required" : "Not Required",
             quest->reward, quest->timer, quest->mobnum,
             DC::getInstance()->mob_index.contains(quest->mobnum) && DC::getInstance()->mob_index[quest->mobnum].mob ? qPrintable(DC::getInstance()->mob_index[quest->mobnum].mob->short_desc) : "no current mob",
             quest->objnum, quest->objkey,
             quest->objshort, quest->objlong, qPrintable(quest->hint1), quest->hint2, quest->hint3);
      return;
    }
  }
  ch->sendln("That quest doesn't exist.");
}

bool check_available_quest(CharacterPtr ch, quest_info *quest)
{
  if (!quest)
    return false;

  if (ch->getLevel() >= quest->level && !check_quest_current(ch, quest->number) && !check_quest_complete(ch, quest->number) && !(quest->active))
    return true;

  return false;
}

bool check_quest_current(CharacterPtr ch, int number)
{
  for (int i = 0; i < QUEST_MAX; i++)
    if (ch->player->quest_current[i] == number)
      return true;
  return false;
}

bool check_quest_cancel(CharacterPtr ch, int number)
{
  for (int i = 0; i < QUEST_MAX_CANCEL; i++)
    if (ch->player->quest_cancel[i] == number)
      return true;
  return false;
}

bool check_quest_complete(CharacterPtr ch, int number)
{
  if (ISSET(ch->player->quest_complete, number))
    return true;
  return false;
}

int get_quest_price(quest_info *quest)
{
  return MIN(500, (int)(3.76 * pow(2.71828, quest->level * 0.0976) + 1));
}

void show_quest_header(CharacterPtr ch)
{
  csendf(ch, "  .-------------------------------------------------------------------------.\n"
             " /.-.                                                                     .-.\\\n"
             "[/   \\                                                                   /   \\]\n"
             "[\\__. !                    $B$2Dark Castle Quest System$R                     ! ._/]\n"
             "[\\  ! /                                                                 \\ !  /]\n"
             "[ `--'                                                                   `--' ]\n"
             "[-----------------------------------------------------------------------------]\n\n");
  return;
}

void show_quest_amount(CharacterPtr ch, int remaining)
{
  csendf(ch,
         "\n $B$2Completed: $7%-4d $2Remaining: $7%-4d $2Total: $7%-4d$R\n", quest_list.size() - remaining, remaining, quest_list.size());
  return;
}

void show_quest_footer(CharacterPtr ch)
{
  quest_info *quest;
  int attempting = 0;
  int completed = 0;
  int total = 0;

  for (quest_list_t::iterator node = quest_list.begin();
       node != quest_list.end();
       node++)
  {
    quest = *node;

    if (ch->getLevel() >= quest->level)
    {
      if (check_quest_current(ch, quest->number))
      {
        // We are attempting this quest currently
        attempting++;
      }

      if (check_quest_complete(ch, quest->number))
      {
        // We did this quest already
        completed++;
      }

      if (!quest->active || check_quest_current(ch, quest->number))
      {
        // No other person is doing this quest right now
        total++;
      }
    }
  }

  csendf(ch,
         "\n $B$2Attempting: $7%-4d $B$2Completed: $7%-4d $2Remaining: $7%-4d $2Total: $7%-4d$R\n",
         attempting, completed, total - completed - attempting, total);

  ch->sendln("[-----------------------------------------------------------------------------]");
  return;
}

int show_one_quest(CharacterPtr ch, quest_info *quest, int count)
{
  int i, amount = 0;

  csendf(ch, " $B$2Name:$7 %-35s    $B$2Quest Number:$7 %d$R\n"
             " $B$2Hint:$7 %-52s$R\n",
         quest->name, quest->number, qPrintable(quest->hint1));
  if (quest->hint2)
    csendf(ch, " $B$7%-52s$R\n", quest->hint2);
  if (quest->hint3)
    csendf(ch, " $B$7%-52s$R\n", quest->hint3);
  if (quest->timer)
  {
    for (i = 0; i < QUEST_MAX; i++)
    {
      if (quest->number == ch->player->quest_current[i])
      {
        amount = ch->player->quest_current_ticksleft[i];
      }

      if (!amount)
      {
        logentry(QStringLiteral("Somebody passed a quest into here that they don't really have."), IMMORTAL, DC::LogChannel::LOG_BUG);
      }

      csendf(ch, " $B$2Level:$7 %d  $2Time remaining:$7 %-7ld  $2Reward:$7 %-5d$R\n\n",
             quest->level, amount, quest->reward);
    }
  }
  else
  {
    csendf(ch, " $B$2Level:$7 %d  $2Reward:$7 %-5d$R\n\n",
           quest->level, quest->reward);
  }
  return ++count;
}

int show_one_complete_quest(CharacterPtr ch, quest_info *quest, int count)
{
  ch->send(QStringLiteral(" $B$2Name:$7 %1 $2Reward:$7 %2$R\n").arg(quest->name, -35).arg(quest->reward, -5));
  return ++count;
}

int show_one_available_quest(CharacterPtr ch, quest_info *quest, int count)
{
  char buffer[MAX_STRING_LENGTH];
  // Create a format std::string based on a space offset that takes color codes into account
  snprintf(buffer, MAX_STRING_LENGTH, "$B$7%3d. $2Name:$7 %%-%zus$R Cost: %%-4d%%1s Reward: %%-4d\n", quest->number, 35 + (strlen(quest->name) - nocolor_strlen(quest->name)));

  csendf(ch, buffer, quest->name, quest->cost, quest->brownie ? "$5*$R" : "", quest->reward);
  return ++count;
}

void show_available_quests(CharacterPtr ch)
{
  int count = 0;
  quest_info *quest;

  show_quest_header(ch);

  for (quest_list_t::iterator node = quest_list.begin(); node != quest_list.end(); node++)
  {
    quest = *node;

    if (check_available_quest(ch, quest))
    {
      count = show_one_available_quest(ch, quest, count);
      //         if(count >= QUEST_SHOW) break;
    }
  }
  if (!count)
    ch->sendln("$B$7There are currently no available quests for you, try later.$R");
  else
    //       show_quest_amount(ch, count);

    show_quest_footer(ch);

  return;
}

void show_canceled_quests(CharacterPtr ch)
{
  int count = 0;
  quest_info *quest;

  show_quest_header(ch);

  for (quest_list_t::iterator node = quest_list.begin(); node != quest_list.end(); node++)
  {
    quest = *node;

    if (check_quest_cancel(ch, quest->number))
      count = show_one_complete_quest(ch, quest, count);
  }
  //   show_quest_amount(ch, count);
  show_quest_footer(ch);

  return;
}

void show_current_quests(CharacterPtr ch)
{
  int num_attempting = 0;
  quest_info *quest;

  show_quest_header(ch);

  for (quest_list_t::iterator node = quest_list.begin(); node != quest_list.end(); node++)
  {
    quest = *node;

    if (check_quest_current(ch, quest->number))
      num_attempting = show_one_quest(ch, quest, num_attempting);
  }
  show_quest_footer(ch);

  return;
}

void show_complete_quests(CharacterPtr ch)
{
  int count = 0;
  quest_info *quest;

  show_quest_header(ch);

  for (quest_list_t::iterator node = quest_list.begin(); node != quest_list.end(); node++)
  {
    quest = *node;

    if (check_quest_complete(ch, quest->number))
      count = show_one_complete_quest(ch, quest, count);
  }
  //   show_quest_amount(ch, count);
  show_quest_footer(ch);

  return;
}

int start_quest(CharacterPtr ch, quest_info *quest)
{
  int count = 0;
  uint16_t price;
  ObjectPtr obj, brownie = 0;
  CharacterPtr mob;
  char buf[MAX_STRING_LENGTH];
  CharacterPtr qmaster = get_mob_vnum(QUEST_MASTER);

  if (check_quest_current(ch, quest->number))
  {
    sprintf(buf, "q%d", quest->number);
    obj = get_obj(buf);
    if (!obj)
      return 0;
  }

  if (!check_available_quest(ch, quest))
  {
    ch->sendln("That quest is not available to you.");
    return ReturnValue::eFAILURE;
  }

  while (count < QUEST_MAX)
  {
    if (ch->player->quest_current[count] == -1)
      break;
    count++;
    if (count == QUEST_MAX)
    {
      ch->sendln("You've got too many quests started already.");
      return ReturnValue::eEXTRA_VALUE;
    }
  }

  price = quest->cost;
  if (GET_PLATINUM(ch) < price)
  {
    ch->send(QStringLiteral("You need %1 platinum coins to start this quest, which you don't have!\n").arg(price));
    return ReturnValue::eEXTRA_VAL2;
  }

  if (quest->brownie)
  {
    brownie = get_obj_in_list_num(27906, ch->carrying);
    if (!brownie)
    {
      csendf(ch, "You need a brownie point to start this quest!\n", price);
      return ReturnValue::eEXTRA_VAL2;
    }
  }

  int dontwannabeinthisforever = 0;

  if (!quest->number)
  { // recurring quest
    while (++dontwannabeinthisforever < 100)
    {
      mob = get_mob_vnum(number(1, 34000));
      if (mob && (mob->getLevel() < 90) && DC::getInstance()->zones.value(DC::getInstance()->world[mob->in_room].zone).isNoHunt() == false && (mob->description.size() > 80))
        break;
    }
    if (dontwannabeinthisforever >= 100)
      mob = {};
    else
      quest->hint1 = mob->description;
  }
  else
    mob = get_mob_vnum(quest->mobnum);

  if (!mob)
  {
    ch->sendln("This quest is temporarily unavailable.");
    return ReturnValue::eFAILURE;
  }

  obj = clone_object(quest->objnum);
  obj->short_description = str_hsh(quest->objshort);
  obj->long_description = str_hsh(quest->objlong);

  sprintf(buf, "%s %s q%d", quest->objkey, GET_NAME(ch), quest->number);
  obj->Name(buf);

  SET_BIT(obj->obj_flags.extra_flags, ITEM_SPECIAL);
  SET_BIT(obj->obj_flags.extra_flags, ITEM_QUEST);

  obj_to_char(obj, mob);
  wear(mob, obj, obj->keywordfind());

  logf(IMMORTAL, DC::LogChannel::LOG_QUEST, "%s started quest %d (%s) costing %d plats %d brownie(s).", GET_NAME(ch), quest->number, quest->name, quest->cost, quest->brownie);

  ch->player->quest_current[count] = quest->number;
  ch->player->quest_current_ticksleft[count] = quest->timer;
  if (quest->number)
    quest->active = true;
  count = 0;
  while (count < QUEST_MAX_CANCEL)
  {
    if (ch->player->quest_cancel[count] == quest->number)
    {
      ch->player->quest_cancel[count] = 0;
      break;
    }
    count++;
  }

  if (quest->brownie)
  {
    csendf(ch, "%s takes a brownie point from you.\n", GET_SHORT(qmaster));
    obj_from_char(brownie);
  }

  csendf(ch, "%s takes %d platinum from you.\n", GET_SHORT(qmaster), price);
  GET_PLATINUM(ch) -= price;

  return ReturnValue::eSUCCESS;
}

int cancel_quest(CharacterPtr ch, quest_info *quest)
{
  int count = 0;

  if (!quest)
    return ReturnValue::eFAILURE;
  if (!check_quest_current(ch, quest->number))
    return ReturnValue::eFAILURE;

  while (count < QUEST_MAX_CANCEL)
  {
    if (!ch->player->quest_cancel[count])
      break;
    count++;
    if (count >= QUEST_MAX_CANCEL)
      return ReturnValue::eEXTRA_VALUE;
  }

  logf(IMMORTAL, DC::LogChannel::LOG_QUEST, "%s canceled quest %d (%s).", GET_NAME(ch), quest->number, quest->name);

  ch->player->quest_cancel[count] = quest->number;

  return stop_current_quest(ch, quest);
}

int complete_quest(CharacterPtr ch, quest_info *quest)
{
  int count = 0;
  ObjectPtr obj;
  char buf[MAX_STRING_LENGTH];

  if (!quest)
    return ReturnValue::eEXTRA_VALUE;

  while (count < QUEST_MAX)
  {
    if (ch->player->quest_current[count] == quest->number)
      break;
    count++;
    if (count >= QUEST_MAX)
    {
      return ReturnValue::eEXTRA_VALUE;
    }
  }
  sprintf(buf, "q%d", quest->number);
  obj = get_obj_in_list(buf, ch->carrying);

  if (!obj)
  {
    ch->sendln("You do not appear to have the quest object yet.");
    return ReturnValue::eFAILURE;
  }

  obj_from_char(obj);
  ch->player->quest_points += quest->reward;
  ch->player->quest_current[count] = -1;
  ch->player->quest_current_ticksleft[count] = 0;
  if (quest->number) // quest 0 is recurring auto quest
    SETBIT(ch->player->quest_complete, quest->number);
  quest->active = false;

  logf(IMMORTAL, DC::LogChannel::LOG_QUEST, "%s completed quest %d (%s) and won %d qpoints.", GET_NAME(ch), quest->number, quest->name, quest->reward);

  return ReturnValue::eSUCCESS;
}

int stop_current_quest(CharacterPtr ch, quest_info *quest)
{
  int count = 0;
  ObjectPtr obj;
  char buf[MAX_STRING_LENGTH];

  if (!quest)
    return ReturnValue::eFAILURE;

  while (count < QUEST_MAX)
  {
    if (ch->player->quest_current[count] == quest->number)
      break;
    count++;
    if (count >= QUEST_MAX)
    {
      return ReturnValue::eFAILURE;
    }
  }
  ch->player->quest_current[count] = -1;
  ch->player->quest_current_ticksleft[count] = 0;
  quest->active = false;
  sprintf(buf, "q%d", quest->number);
  obj = get_obj(buf);
  if (obj)
    extract_obj(obj);

  return ReturnValue::eSUCCESS;
}

int stop_current_quest(CharacterPtr ch, int number)
{
  if (!number)
    return ReturnValue::eFAILURE;

  quest_info *quest = get_quest_data(number);
  return stop_current_quest(ch, quest);
}

int stop_all_quests(CharacterPtr ch)
{
  if (!ch->player)
  {
    return ReturnValue::eFAILURE;
  }

  int retval = 0;

  for (int i = 0; i < QUEST_MAX; i++)
  {
    retval &= stop_current_quest(ch, ch->player->quest_current[i]);
  }
  return retval;
}

void quest_update()
{
  char buf[MAX_STRING_LENGTH];
  CharacterPtr mob;
  ObjectPtr obj;
  quest_info *quest;

  const auto &character_list = DC::getInstance()->character_list;
  for (const auto &i : character_list)
  {
    if (!i->desc || i->isNonPlayer())
      continue;

    for (quest_list_t::iterator node = quest_list.begin(); node != quest_list.end(); node++)
    {
      quest = *node;

      if (quest->timer)
        for (int j = 0; j < QUEST_MAX; j++)
          if (i->player->quest_current[j] == quest->number)
          {
            if (i->player->quest_current_ticksleft[j] <= 0)
            {
              stop_current_quest(i, quest);

              logf(IMMORTAL, DC::LogChannel::LOG_QUEST, "%s ran out of time on quest %d (%s).", GET_NAME(i), quest->number, quest->name);

              i->send(QStringLiteral("Time has expired for %1.  This quest has ended.\n").arg(quest->name));
            }
            i->player->quest_current_ticksleft[j]--;
            break;
          }

      if (check_quest_current(i, quest->number))
      {
        sprintf(buf, "q%d", quest->number);
        obj = get_obj(buf);
        if (!obj)
        {
          if ((mob = get_mob_vnum(quest->mobnum)))
          {
            obj = clone_object(quest->objnum);
            obj->short_description = str_hsh(quest->objshort);
            obj->long_description = str_hsh(quest->objlong);
            sprintf(buf, "%s q%d", quest->objkey, quest->number);
            obj->Name(buf);
            obj_to_char(obj, mob);
            wear(mob, obj, obj->keywordfind());
          }
        }
      }
    }
  }
  DC::getInstance()->removeDead();
}

int quest_handler(CharacterPtr ch, CharacterPtr qmaster, cmd_t cmd, const char *name)
{
  int retval = 0;
  char buf[MAX_STRING_LENGTH];
  quest_info *quest;

  if (cmd != cmd_t::QUEST_LIST)
  {
    quest = get_quest_data(name);
    if (quest == 0)
    {
      ch->sendln("That is not a valid quest name or number.");
      return ReturnValue::eFAILURE;
    }
  }

  switch (cmd)
  {
  case cmd_t::QUEST_LIST:
    qmaster->do_emote("looks at his notes and writes a scroll.");
    sprintf(buf, "%s Here are some currently available quests.", GET_NAME(ch));
    do_psay(qmaster, buf);
    show_available_quests(ch);
    break;
  case cmd_t::QUEST_CANCEL:
    retval = cancel_quest(ch, quest);
    if (isSet(retval, ReturnValue::eSUCCESS))
    {
      sprintf(buf, "%s You may begin this quest again if you speak with me.", GET_NAME(ch));
      do_psay(qmaster, buf);
    }
    else if (isSet(retval, ReturnValue::eEXTRA_VALUE))
    {
      sprintf(buf, "%s You cannot cancel up any more quests without completing some of them.", GET_NAME(ch));
      do_psay(qmaster, buf);
    }
    else
    {
      sprintf(buf, "%s You weren't doing this quest to begin with.", GET_NAME(ch));
      do_psay(qmaster, buf);
    }
    break;
  case cmd_t::QUEST_START:
    retval = start_quest(ch, quest);
    if (isSet(retval, ReturnValue::eSUCCESS))
    {
      if (quest->number)
      {
        sprintf(buf, "%s Excellent!  Let me write down the quest information for you.", GET_NAME(ch));
        do_psay(qmaster, buf);
        qmaster->do_emote("gives up the scroll.");
        show_quest_header(ch);
        show_one_quest(ch, quest, 0);
        show_quest_footer(ch);
      }
      else
      {
        sprintf(buf, "%s I have placed a token of Phire upon a creature somewhere within the realms.", GET_NAME(ch));
        do_psay(qmaster, buf);
        sprintf(buf, "%s Retrieve it for me within 12 hours for a reward!", GET_NAME(ch));
        do_psay(qmaster, buf);
        show_quest_header(ch);
        show_one_quest(ch, quest, 0);
        show_quest_footer(ch);
      }
    }
    else if (isSet(retval, ReturnValue::eEXTRA_VALUE))
    {
      sprintf(buf, "%s You cannot start any more quests without completing some first.", GET_NAME(ch));
      do_psay(qmaster, buf);
    }
    else if (isSet(retval, ReturnValue::eEXTRA_VAL2))
    {
      sprintf(buf, "%s You do not have the required funds to get the clue from me, beggar!", GET_NAME(ch));
      do_psay(qmaster, buf);
    }
    else if (!retval)
    {
      sprintf(buf, "%s The quest item has left this world.  It will appear again soon.", GET_NAME(ch));
      do_psay(qmaster, buf);
    }
    else
    {
      sprintf(buf, "%s Sorry, you cannot start this quest right now.", GET_NAME(ch));
      do_psay(qmaster, buf);
    }
    break;
  case cmd_t::QUEST_FINISH:
    retval = complete_quest(ch, quest);
    if (isSet(retval, ReturnValue::eSUCCESS))
    {
      sprintf(buf, "%s This is it!  Wonderful job, I will add your reward to your current amount of points!", GET_NAME(ch));
      do_psay(qmaster, buf);
      ch->save(cmd_t::SAVE_SILENTLY);
    }
    else if (isSet(retval, ReturnValue::eEXTRA_VALUE))
    {
      sprintf(buf, "%s You weren't doing this quest to begin with.", GET_NAME(ch));
      do_psay(qmaster, buf);
    }
    else
    {
      sprintf(buf, "%s You have not yet completed this quest.", GET_NAME(ch));
      qmaster->do_say(buf);
    }
    break;
  default:
    logentry(QStringLiteral("Bug in quest_handler, how'd they get here?"), IMMORTAL, DC::LogChannel::LOG_BUG);
    return ReturnValue::eFAILURE;
  }
  return retval;
}

// Not used currently. Use quest list or quest start <name> instead of list or buy.
int quest_master(CharacterPtr ch, ObjectPtr obj, cmd_t cmd, char *arg, CharacterPtr owner)
{
  int choice;
  char buf[MAX_STRING_LENGTH];

  if ((cmd != cmd_t::LIST) && (cmd != cmd_t::BUY))
    return ReturnValue::eFAILURE;

  if (IS_AFFECTED(ch, AFF_BLIND))
    return ReturnValue::eFAILURE;

  if (ch->isNonPlayer())
    return ReturnValue::eFAILURE;

  if (cmd == cmd_t::LIST)
  {
    show_available_quests(ch);
    return ReturnValue::eSUCCESS;
  }

  if (cmd == cmd_t::BUY)
  {
    if ((choice = atoi(arg)) == 0 || choice < 0)
    {
      sprintf(buf, "%s Try a number from the list.", GET_NAME(ch));
      owner->do_tell(QString(buf).split(' '));
      return ReturnValue::eSUCCESS;
    }
    switch (atoi(arg))
    {
    case 1:
      owner->do_say("Sure, bum.");
      break;
    default:
      sprintf(buf, "%s I don't offer that service.", GET_NAME(ch));
      owner->do_tell(QString(buf).split(' '));
      break;
    }
  }

  return ReturnValue::eSUCCESS;
}

int do_quest(CharacterPtr ch, const char *args, cmd_t cmd)
{
  int retval = 0;
  CharacterPtr qmaster = get_mob_vnum(QUEST_MASTER);
  auto arguments = QString(args).trimmed().split(' ');
  auto function = arguments.value(0);
  auto name = arguments.mid(1).join(' ');

  if (is_abbrev(function, "current"))
    show_current_quests(ch);
  else if (is_abbrev(function, "canceled") && name.isEmpty())
    show_canceled_quests(ch);
  else if (is_abbrev(function, "completed"))
    show_complete_quests(ch);
  else if (is_abbrev(function, "list"))
  {
    if (!qmaster)
      return ReturnValue::eFAILURE;
    if (ch->in_room != qmaster->in_room)
      ch->sendln("You must ask the Quest Master for available quests.");
    else
      retval = quest_handler(ch, qmaster, cmd_t::QUEST_LIST, 0);
  }
  else if (is_abbrev(function, "cancel") && !name.isEmpty())
  {
    if (!qmaster)
      return ReturnValue::eFAILURE;
    if (ch->in_room != qmaster->in_room)
      ch->sendln("You must let the Quest Master know of your intentions.");
    else
      retval = quest_handler(ch, qmaster, cmd_t::QUEST_CANCEL, qPrintable(name));
    return retval;
  }
  else if (is_abbrev(function, "start") && !name.isEmpty())
  {
    if (!qmaster)
      return ReturnValue::eFAILURE;
    if (ch->in_room != qmaster->in_room)
      ch->sendln("You may only begin quests given from the Quest Master.");
    else
      retval = quest_handler(ch, qmaster, cmd_t::QUEST_START, qPrintable(name));
    return retval;
  }
  else if (is_abbrev(function, "finish") && !name.isEmpty())
  {
    if (!qmaster)
      return ReturnValue::eFAILURE;
    if (ch->in_room != qmaster->in_room)
      ch->sendln("You may only finish quests in the presence of the Quest Master.");
    else
      retval = quest_handler(ch, qmaster, cmd_t::QUEST_FINISH, qPrintable(name));
    return retval;
  }
  else if (is_abbrev(function, "reset"))
  {
    if (!qmaster)
    {
      return ReturnValue::eFAILURE;
    }

    if (ch->in_room != qmaster->in_room)
    {
      ch->sendln("You may only reset all quests in the presence of the Quest Master.");
      return ReturnValue::eFAILURE;
    }

    quest_info *quest;
    int attempting = 0;
    int completed = 0;
    int total = 0;
    for (quest_list_t::iterator node = quest_list.begin(); node != quest_list.end(); node++)
    {
      quest = *node;

      if (ch->getLevel() >= quest->level)
      {
        if (check_quest_current(ch, quest->number))
        {
          // We are attempting this quest currently
          attempting++;
        }

        if (check_quest_complete(ch, quest->number))
        {
          // We did this quest already
          completed++;
        }

        if (!quest->active || check_quest_current(ch, quest->number))
        {
          // No other person is doing this quest right now
          total++;
        }
      }
    }

    if (completed < 100)
    {
      ch->sendln("You will need to complete at least 100 quests before you can reset.");
      return ReturnValue::eFAILURE;
    }

    if (GET_PLATINUM(ch) < 2000)
    {
      ch->sendln("You need 2000 platinum coins to reset all quests, which you don't have!");
      return ReturnValue::eEXTRA_VAL2;
    }

    ObjectPtr brownie = get_obj_in_list_num(27906, ch->carrying);
    if (!brownie)
    {
      ch->sendln("You need a brownie point to reset all quests!");
      return ReturnValue::eFAILURE;
    }

    csendf(ch, "%s takes 2000 platinum from you.\n", GET_SHORT(qmaster));
    GET_PLATINUM(ch) -= 2000;
    csendf(ch, "%s takes a brownie point from you.\n", GET_SHORT(qmaster));
    obj_from_char(brownie);

    stop_all_quests(ch);
    for (int i = 0; i < QUEST_MAX; i++)
    {
      ch->player->quest_current[i] = -1;
      ch->player->quest_current_ticksleft[i] = 0;
    }
    memset(ch->player->quest_cancel, 0, sizeof(ch->player->quest_cancel));
    memset(ch->player->quest_complete, 0, sizeof(ch->player->quest_complete));
    ch->sendln("All quests have been reset.");
    return retval;
  }
  else
  {
    csendf(ch, "Usage: quest current            (lists current quests)\n"
               "       quest completed          (lists completed quests)\n"
               "       quest canceled           (lists canceled quests)\n\n"
               "The following commands may only be used at the Quest Master.\n"
               "       quest list               (lists available quests)\n"
               "       quest cancel <name or #> (cancel the current quest)\n"
               "       quest start <name or #>  (starts a new quest)\n"
               "       quest finish <name or #> (finishes a current quest)\n"
               "       quest reset              (reset all quests. costs 2k plats, 1 brownie)\n"
               "\n");
    return ReturnValue::eFAILURE;
  }

  return ReturnValue::eSUCCESS;
}

int do_qedit(CharacterPtr ch, const char *args, cmd_t cmd)
{
  auto argumentsStr = QString(args).trimmed();
  auto arguments = argumentsStr.split(' ');
  auto function = arguments.value(0);
  arguments.removeFirst();

  bool ok = false;
  auto quest_id = function.toULongLong(&ok);
  if (ok)
  {
    function = "edit";
  }

  int holdernum;
  int i, lownum, highnum;
  quest_info *quest = {};
  CharacterPtr vict = {};

  if (function.isEmpty())
  {
    csendf(ch, "Usage: qedit list                      (list all quest names and numbers)\n"
               "       qedit list <lownum> <highnum>   (lists names and numbers between)\n"
               "       qedit show <number>             (show detailed information)\n"
               "       qedit <number> <field> <value>  (edit a quest)\n"
               "       qedit new <name>                (add a quest)\n"
               "       qedit save                      (saves all quests)\n"
               "       qedit stat <playername>         (show player's current qpoints)\n"
               "       qedit set <playername> <value>  (alter player's current qpoints)\n"
               "       qedut reset <playername>\n"
               "\n"
               "Valid qedit fields:\n");

    // Display all of qedit's valid fields in rows of 4 columns
    //
    const char **tmp = valid_fields;
    int i = 0;
    while (*tmp != nullptr)
    {
      ch->send(QStringLiteral("%1\t").arg(*tmp));
      if (++i % 4 == 0)
      {
        ch->sendln("");
      }
      tmp++;
    }
    ch->sendln("");

    return ReturnValue::eFAILURE;
  }

  if (is_abbrev(function, "save"))
  {
    ch->sendln("Quests saved.");
    return save_quests();
  }

  if (is_abbrev(function, "new"))
  {
    auto name = arguments.join(' ');
    if (name.isEmpty())
    {
      ch->sendln("Usage: qedit new <name>");
      return ReturnValue::eFAILURE;
    }
    else
    {
      quest = get_quest_data(qPrintable(name));
      if (quest)
      {
        ch->sendln("A quest by this name already exists.");
        return ReturnValue::eFAILURE;
      }
      else
      {
        do_add_quest(ch, qPrintable(name));
        return ReturnValue::eSUCCESS;
      }
    }
  }

  if (function == "edit" && arguments.isEmpty())
  {
    show_quest_info(ch, quest_id);
    return ReturnValue::eSUCCESS;
  }

  if (is_abbrev(function, "stat"))
  {
    auto name = arguments.value(0);
    if (name.isEmpty())
    {
      ch->sendln("Usage: qedit stat <playername>");
      return ReturnValue::eFAILURE;
    }
    else
    {
      if (!(vict = get_char_vis(ch, name)) || vict->isNonPlayer())
      {
        ch->sendln("No living thing by that name.");
        return ReturnValue::eFAILURE;
      }

      ch->sendln(u"%1's quest points: %2"_s.arg(vict->getName()).arg(vict->player->quest_points));
    }
    return ReturnValue::eSUCCESS;
  }

  if (is_abbrev(function, "reset"))
  {
    auto name = arguments.value(0);

    if (name.isEmpty())
    {
      ch->sendln("Usage: qedit reset <playername>");
      return ReturnValue::eFAILURE;
    }
    else
    {
      if (!(vict = get_char_vis(ch, name)) || vict->isNonPlayer())
      {
        ch->sendln("No living thing by that name.");
        return ReturnValue::eFAILURE;
      }

      memset(vict->player->quest_cancel, 0, sizeof(vict->player->quest_cancel));
      memset(vict->player->quest_complete, 0, sizeof(vict->player->quest_complete));

      ch->send(QStringLiteral("Reset quests for player %1\n").arg(GET_NAME(vict)));
      vict->save(cmd_t::SAVE_SILENTLY);
      return ReturnValue::eSUCCESS;
    }
  }

  if (is_abbrev(function, "set"))
  {
    auto name = arguments.value(0);
    auto valueStr = arguments.value(1);
    auto value = valueStr.toULongLong();
    if (name.isEmpty() || valueStr.isEmpty() || !value)
    {
      ch->sendln("Usage: qedit set <playername> <value>");
      return ReturnValue::eFAILURE;
    }
    else
    {
      if (!(vict = get_char_vis(ch, name)) || vict->isNonPlayer())
      {
        ch->sendln("No living thing by that name.");
        return ReturnValue::eFAILURE;
      }

      logquest(u"%1 set %2's quest points from %3 to %4."_s.arg(ch->getName()).arg(vict->getName()).arg(vict->player->quest_points).arg(value));
      ch->sendln(u"Setting %1's quest points from %2 to %3."_s.arg(vict->getName()).arg(vict->player->quest_points).arg(value));

      vict->player->quest_points = value;
    }
    return ReturnValue::eSUCCESS;
  }

  if (is_abbrev(function, "show"))
  {
    quest_id = arguments.value(0).toULongLong();
    if (!quest_id)
      ch->sendln("Usage: qedit show <number>");
    else
      show_quest_info(ch, quest_id);
    return ReturnValue::eSUCCESS;
  }
  if (is_abbrev(function, "list") && arguments.isEmpty())
  {
    list_quests(ch, 0, QUEST_TOTAL);
    return ReturnValue::eSUCCESS;
  }
  else if (is_abbrev(function, "list"))
  {
    auto arg1 = arguments.value(0);
    auto arg2 = arguments.value(1);
    lownum = MAX(0ULL, arg1.toULongLong());
    highnum = MIN(QUEST_TOTAL, arg2.toULongLong());
    if (lownum && highnum)
    {
      if (lownum > highnum)
      {
        holdernum = lownum;
        lownum = highnum;
        highnum = holdernum;
      }
      list_quests(ch, lownum, highnum);
    }
    else
      list_quests(ch, lownum, QUEST_TOTAL);
    return ReturnValue::eSUCCESS;
  }

  if (!quest_id)
  {
    ch->sendln("Usage: qedit <number> <field> <value>");
    return ReturnValue::eFAILURE;
  }

  holdernum = quest_id;

  if (holdernum <= 0 || holdernum > QUEST_TOTAL)
  {
    ch->sendln("Invalid quest number.");
    return ReturnValue::eFAILURE;
  }

  if (!(quest = get_quest_data(holdernum)))
  {
    ch->sendln("That quest doesn't exist.");
    return ReturnValue::eFAILURE;
  }
  auto field = arguments.value(0);
  auto value = arguments.value(1);
  if (field.isEmpty())
  {
    ch->sendln("Valid fields: name, level, cost, brownie, objnum, objshort, objlong, objkey, mobnum, timer, reward or hints.");
    return ReturnValue::eFAILURE;
  }

  if (value.isEmpty())
  {
    ch->sendln("You must enter a value.");
    return ReturnValue::eFAILURE;
  }

  i = 0;
  while (valid_fields[i] != nullptr)
  {
    if (is_abbrev(field, valid_fields[i]))
      break;
    else
      i++;
  }

  if (valid_fields[i] == nullptr)
  {
    ch->sendln("Valid fields: name, level, cost, brownie, objnum, objshort, objlong, objkey, mobnum, timer, reward, hint1, hint2, or hint3.");
    return ReturnValue::eFAILURE;
  }

  quest_info *oldquest;

  switch (i)
  {
  case 0: // name
    oldquest = get_quest_data(qPrintable(arguments.mid(1).join(' ')));
    if (oldquest)
    {
      ch->sendln("A quest by this name already exists.");
      return ReturnValue::eFAILURE;
    }
    else
    {
      ch->send(QStringLiteral("Name changed from %1 ").arg(quest->name));
      quest->name = str_hsh(qPrintable(arguments.mid(1).join(' ')));
      ch->send(QStringLiteral("to %1.\n").arg(quest->name));
    }
    break;
  case 1: // level
    ch->send(QStringLiteral("Level changed from %1 ").arg(quest->level));
    quest->level = value.toInt();
    ch->send(QStringLiteral("to %1.\n").arg(quest->level));
    break;
  case 2: // objnum
    ch->send(QStringLiteral("Objnum changed from %1 ").arg(quest->objnum));
    quest->objnum = value.toInt();
    ch->send(QStringLiteral("to %1.\n").arg(quest->objnum));
    break;
  case 3: // objshort
    ch->send(QStringLiteral("Objshort changed from %1 ").arg(quest->objshort));
    quest->objshort = str_hsh(qPrintable(arguments.mid(1).join(' ')));
    ch->send(QStringLiteral("to %1.\n").arg(quest->objshort));
    break;
  case 4: // objlong
    ch->send(QStringLiteral("Objlong changed from %1 ").arg(quest->objlong));
    quest->objlong = str_hsh(qPrintable(arguments.mid(1).join(' ')));
    ch->send(QStringLiteral("to %1.\n").arg(quest->objlong));
    break;
  case 5: // objkey
    ch->send(QStringLiteral("Objkey changed from %1 ").arg(quest->objkey));
    quest->objkey = str_hsh(qPrintable(arguments.mid(1).join(' ')));
    ch->send(QStringLiteral("to %1.\n").arg(quest->objkey));
    break;
  case 6: // mobnum
    ch->send(QStringLiteral("Mobnum changed from %1 ").arg(quest->mobnum));
    quest->mobnum = value.toInt();
    ch->send(QStringLiteral("to %1.\n").arg(quest->mobnum));
    break;
  case 7: // timer
    ch->send(QStringLiteral("Timer changed from %1 ").arg(quest->timer));
    quest->timer = value.toInt();
    ch->send(QStringLiteral("to %1.\n").arg(quest->timer));
    break;
  case 8: // reward
    ch->send(QStringLiteral("Reward changed from %1 ").arg(quest->reward));
    quest->reward = value.toInt();
    ch->send(QStringLiteral("to %1.\n").arg(quest->reward));
    break;
  case 9: // hint1
    csendf(ch, "Hint #1 changed from %s ", qPrintable(quest->hint1));
    quest->hint1 = str_hsh(qPrintable(arguments.mid(1).join(' ')));
    csendf(ch, "to %s.\n", qPrintable(quest->hint1));
    break;
  case 10: // hint2
    csendf(ch, "Hint #2 changed from %s ", quest->hint2);
    quest->hint2 = str_hsh(qPrintable(arguments.mid(1).join(' ')));
    csendf(ch, "to %s.\n", quest->hint2);
    break;
  case 11: // hint3
    csendf(ch, "Hint #3 changed from %s ", quest->hint3);
    quest->hint3 = str_hsh(qPrintable(arguments.mid(1).join(' ')));
    csendf(ch, "to %s.\n", quest->hint3);
    break;
  case 12: // cost
    ch->send(QStringLiteral("Cost changed from %1 ").arg(quest->cost));
    quest->cost = value.toInt();
    ch->send(QStringLiteral("to %1.\n").arg(quest->cost));
    break;
  case 13: // brownie
    if (quest->brownie)
    {
      ch->sendln("Brownie toggled to NOT required.");
      quest->brownie = 0;
    }
    else
    {
      ch->sendln("Brownie toggled to required.");
      quest->brownie = 1;
    }
    break;
  default:
    logentry(QStringLiteral("Screw up in do_edit_quest, whatsamaddahyou?"), IMMORTAL, DC::LogChannel::LOG_BUG);
    return ReturnValue::eFAILURE;
  }
  return ReturnValue::eSUCCESS;
}

int quest_vendor(CharacterPtr ch, ObjectPtr obj, cmd_t cmd, const char *arg, CharacterPtr owner)
{
  char buf[MAX_STRING_LENGTH];
  int rnum = 0;

  // list & buy & sell
  if ((cmd != cmd_t::LIST) && (cmd != cmd_t::BUY) && (cmd != cmd_t::SELL))
  {
    return ReturnValue::eFAILURE;
  }

  if (!CAN_SEE(ch, owner))
  {
    return ReturnValue::eFAILURE;
  }

  if (ch->isNonPlayer())
  {
    return ReturnValue::eFAILURE;
  }

  if (!CAN_SEE(owner, ch))
  {
    owner->do_say("I don't trade with people I can't see!");
    return ReturnValue::eSUCCESS;
  }

  if (cmd == cmd_t::LIST)
  { /* List */
    ch->sendln("$B$2Orro tells you, 'This is what I can do for you...$R ");
    ch->sendln("$BQuest Equipment:$R");

    int n = 0;
    for (int qvnum = 27975; qvnum < 27997; qvnum++)
    {
      rnum = qvnum;
      if (DC::getInstance()->obj_index.contains(rnum))
      {
        char *buffer = gl_item(DC::getInstance()->obj_index[rnum].item, n++, ch, false);
        ch->send(buffer);
        dc_free(buffer);
      }
    }
    for (int qvnum = 27943; qvnum <= 27953; qvnum++)
    {
      rnum = qvnum;
      if (DC::getInstance()->obj_index.contains(rnum))
      {
        char *buffer = gl_item(DC::getInstance()->obj_index[rnum].item, n++, ch, false);
        ch->send(buffer);
        dc_free(buffer);
      }
    }
    for (int qvnum = 3124; qvnum <= 3128; qvnum++)
    {
      rnum = qvnum;
      if (DC::getInstance()->obj_index.contains(rnum))
      {
        char *buffer = gl_item(DC::getInstance()->obj_index[rnum].item, n++, ch, false);
        ch->send(buffer);
        dc_free(buffer);
      }
    }
    for (int qvnum = 3151; qvnum <= 3158; qvnum++)
    {
      rnum = qvnum;
      if (DC::getInstance()->obj_index.contains(rnum))
      {
        char *buffer = gl_item(DC::getInstance()->obj_index[rnum].item, n++, ch, false);
        ch->send(buffer);
        dc_free(buffer);
      }
    }
  }
  else if (cmd == cmd_t::BUY)
  { /* buy */
    char arg2[MAX_INPUT_LENGTH];
    one_argument(arg, arg2);

    if (!is_number(arg2))
    {
      owner->do_tell(QStringLiteral("%1 Sorry, mate. You type buy <number> to specify what you want..").arg(GET_NAME(ch)).split(' '));
      return ReturnValue::eSUCCESS;
    }

    bool FOUND = false;
    int want_num = atoi(arg2) - 1;
    int n = 0;
    for (int qvnum = 27975; qvnum <= 27996; qvnum++)
    {
      rnum = qvnum;
      if (DC::getInstance()->obj_index.contains(rnum) && n++ == want_num)
      {
        FOUND = true;
        break;
      }
    }
    if (!FOUND)
    {
      for (int qvnum = 27943; qvnum <= 27953; qvnum++)
      {
        rnum = qvnum;
        if (DC::getInstance()->obj_index.contains(rnum) && n++ == want_num)
        {
          FOUND = true;
          break;
        }
      }
    }
    if (!FOUND)
    {
      for (int qvnum = 3124; qvnum <= 3128; qvnum++)
      {
        rnum = qvnum;
        if (DC::getInstance()->obj_index.contains(rnum) && n++ == want_num)
        {
          FOUND = true;
          break;
        }
      }
    }
    if (!FOUND)
    {
      for (int qvnum = 3151; qvnum <= 3158; qvnum++)
      {
        rnum = qvnum;
        if (DC::getInstance()->obj_index.contains(rnum) && n++ == want_num)
        {
          FOUND = true;
          break;
        }
      }
    }

    if (!FOUND)
    {
      owner->do_tell(QStringLiteral("%1 Don't have that I'm afraid. Type \"list\" to see my wares.").arg(GET_NAME(ch)).split(' '));
      return ReturnValue::eSUCCESS;
    }

    ObjectPtr obj;
    obj = clone_object(rnum);

    /*      if (class_restricted(ch, obj)) {
         sprintf(buf, "%s That item is meant for another class.", GET_NAME(ch));
         do_tell(owner, buf);
         extract_obj(obj);
         return ReturnValue::eSUCCESS;
          } else if (size_restricted(ch, obj)) {
         sprintf(buf, "%s That item would not fit you.", GET_NAME(ch));
         do_tell(owner, buf);
         extract_obj(obj);
         return ReturnValue::eSUCCESS;
          } else */
    if (isSet(obj->obj_flags.more_flags, ITEM_UNIQUE) &&
        search_char_for_item(ch, obj->vnum_, false))
    {
      owner->do_tell(QStringLiteral("%1 You already have one of those.").arg(GET_NAME(ch)).split(' '));
      extract_obj(obj);
      return ReturnValue::eSUCCESS;
    }

    if (GET_QPOINTS(ch) < (unsigned int)(obj->obj_flags.cost / 10000))
    {
      owner->do_tell(QStringLiteral("%1 Come back when you've got the qpoints.").arg(GET_NAME(ch)).split(' '));
      extract_obj(obj);
      return ReturnValue::eSUCCESS;
    }

    GET_QPOINTS(ch) -= (obj->obj_flags.cost / 10000);

    SET_BIT(obj->obj_flags.more_flags, ITEM_24H_NO_SELL);
    SET_BIT(obj->obj_flags.more_flags, ITEM_CUSTOM);
    obj->no_sell_expiration = time(nullptr) + (60 * 60 * 24);

    obj_to_char(obj, ch);
    owner->do_tell(QStringLiteral("%1 Here's your %2$B$2. Have a nice time with it.").arg(GET_NAME(ch)).arg(obj->short_description).split(' '));
    return ReturnValue::eSUCCESS;
  }
  else if (cmd == cmd_t::SELL)
  { /* Sell */
    char arg2[MAX_INPUT_LENGTH];
    one_argument(arg, arg2);

    ObjectPtr obj = get_obj_in_list_vis(ch, arg2, ch->carrying);
    if (!obj)
    {
      owner->do_tell(QStringLiteral("%1 Try that on the kooky meta-physician..").arg(GET_NAME(ch)).split(' '));
      return ReturnValue::eSUCCESS;
    }

    if (!obj->isQuest())
    {
      owner->do_tell(QStringLiteral("%1 I only buy quest equipment.").arg(GET_NAME(ch)).split(' '));
      return ReturnValue::eSUCCESS;
    }

    if (isSet(obj->obj_flags.more_flags, ITEM_24H_NO_SELL))
    {
      time_t now = time(nullptr);
      time_t expires = obj->no_sell_expiration;
      if (now < expires)
      {
        owner->do_tell(QStringLiteral("%1 I won't buy that for another %2 seconds.").arg(GET_NAME(ch)).arg(expires - now).split(' '));
        return ReturnValue::eSUCCESS;
      }
    }

    int cost = obj->obj_flags.cost / 10000.0;

    owner->do_tell(QStringLiteral("%1 I'll give you %2 qpoints for that. Thanks for shoppin'.").arg(GET_NAME(ch)).arg(cost).split(' '));
    extract_obj(obj);
    GET_QPOINTS(ch) += cost;
    return ReturnValue::eSUCCESS;
  }

  return ReturnValue::eSUCCESS;
}
