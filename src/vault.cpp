
#include <sys/stat.h>
#include <unistd.h>
#include <fmt/format.h>
#include <qcompare.h>
#include <qsharedpointer.h>
#include <qchar.h>
#include <qcontainerfwd.h>
#include <qfile.h>
#include <qiodevice.h>
#include <qiodevicebase.h>
#include <qlist.h>
#include <qlogging.h>
#include <qmap.h>
#include <qminmax.h>
#include <qnamespace.h>
#include <qstring.h>
#include <qswap.h>
#include <qtextstream.h>
#include <qtypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <time.h>
#include <cstring>
#include <string>
#include <list>
#include <algorithm>
#include <iterator>
#include <map>
#include <tuple>
#include <vector>
#ifdef TRACY_ENABLE
#include <tracy/Tracy.hpp>
#endif
#include "DC/obj.h"
#include "DC/structs.h"
#include "DC/db.h"
#include "DC/utility.h"
#include "DC/memory.h"
#include "DC/vault.h"
#include "DC/room.h"
#include "DC/DC.h"
#include "DC/act.h"
#include "DC/handler.h"
#include "DC/connect.h"
#include "DC/returnvals.h"
#include "DC/interp.h"
#include "DC/clan.h" // clan right
#include "DC/inventory.h"
#include "DC/dcstdio.h"
#include "DC/Index.h"
#include "DC/Trace.h"
#include "DC/character.h"
#include "DC/common.h"
#include "DC/levels.h"
#include "DC/player.h"

class vault_search_parameter
{
public:
  vault_search_parameter();
  ~vault_search_parameter();
  vault_search_type type;

  QString str_argument;
  int int_argument;
};

vault_search_parameter::vault_search_parameter()
    : type(vault_search_type::UNDEFINED)
{
}

vault_search_parameter::~vault_search_parameter()
{
}

int total_vaults = 0;
int get_line(FILEPtr fl, char *buf);

CharacterPtr find_owner(QString name);
void vault_log(CharacterPtr ch, QString owner);
QString clanVName(quint64 clan_id);
void vault_search_usage(CharacterPtr ch);

vault_data *has_vault(QString name)
{
  vault_data *vault;

  for (vault = vault_table; vault; vault = vault->next)
    if (vault && !name.compare(vault->owner, Qt::CaseInsensitive))
      return vault;
  CharacterPtr ch = find_owner(name);
  if (ch && ch->getLevel() >= 10)
  {
    add_new_vault(GET_NAME(ch), 0);
    for (vault = vault_table; vault; vault = vault->next)
      if (vault && !name.compare(vault->owner, Qt::CaseInsensitive))
      {
        //	 ch->sendln("A vault was created for you.");
        return vault;
      }
  }
  return 0;
}

void remove_from_object_list(ObjectPtr obj)
{
  ObjectPtr tObj, pObj = {};
  for (tObj = DC::getInstance()->object_list; tObj; tObj = tObj->next)
  {
    if (tObj == obj)
    {
      if (pObj)
        pObj->next = tObj->next;
      else
        DC::getInstance()->object_list = tObj->next;
      tObj->next = {};
      break;
    }
    pObj = tObj;
  }
}

void save_vault(QString name)
{
  vault_data *vault;
  vault_access_data *access;
  vault_items_data *items;

  if (name.isEmpty())
  {
    return;
  }
  name = name.toLower();
  name[0] = name[0].toUpper();

  if (!(vault = has_vault(name)))
    return;

  CharacterPtr ch = find_owner(name);
  if (ch)
    if (vault->size < ch->getLevel() * 10)
      vault->size = ch->getLevel() * 10;

  QString fname = QStringLiteral("../vaults/%1/%2.vault").arg(name[0]).arg(name);

  QFile file(fname);
  if (!file.open(QIODeviceBase::WriteOnly | QIODeviceBase::Text))
  {
    logentry(QStringLiteral("save_vault: could not open vault file for [%1].").arg(fname), IMMORTAL, DC::LogChannel::LOG_BUG);
    return;
  }

  QTextStream out(&file);
  out << QStringLiteral("S %1\n").arg(vault->size);
  out << QStringLiteral("G %1\n").arg(vault->gold);

  for (items = vault->items; items; items = items->next)
  {
    ObjectPtr obj = items->obj ? items->obj : get_obj(items->item_vnum);
    if (obj == 0)
      continue;

    out << QStringLiteral("O %1 %2 %3\n").arg(items->item_vnum).arg(items->count).arg(items->obj ? 1 : 0);
    if (items->obj)
      write_object(items->obj, out);
  }

  for (access = vault->access; access; access = access->next)
    out << QStringLiteral("A %1\n").arg(access->name);

  out << "$\n";
}

void Character::vault_access(QString who)
{
  vault_access_data *access;
  vault_data *vault = {};

  if (!vault && !(vault = has_vault(getName())))
  {
    sendln("You don't seem to have a vault.");
    return;
  }

  if (who.isEmpty())
  {
    send("The following people have access to your vault:\n");
    for (access = vault->access; access; access = access->next)
      send(QStringLiteral("%1\n").arg(access->name));
    return;
  }

  if (dc_->has_vault_access(who, vault))
    remove_vault_access(who, vault);
  else
    add_vault_access(who, vault);
}

void Character::vault_myaccess(QString arg)
{
  vault_data *vault;

  if (!arg.isEmpty())
  {
    if (!(vault = has_vault(arg)))
    {
      sendln("No such player.");
      return;
    }
    if (!dc_->has_vault_access(GET_NAME(this), vault))
    {
      sendln("You do not have access to that vault anyway.");
      return;
    }
    access_remove(GET_NAME(this), vault);
    sendln("You remove your access to that vault.");
    return;
  }

  sendln("You have access to the following vaults:");
  for (vault = vault_table; vault; vault = vault->next)
    if (vault && dc_->has_vault_access(this, vault))
      send(QStringLiteral("%1\n").arg(vault->owner));
}

void Character::vault_balance(QString owner)
{
  if (owner.isEmpty())
    return;

  owner[0] = owner[0].toUpper();
  bool self = false;
  if (owner == getName())
    self = true;

  auto vault = has_vault(owner);
  if (!vault)
  {
    if (self)
      send("You don't have a vault.\n");
    else
      send(QStringLiteral("%1 doesn't have a vault.\n").arg(owner));
    return;
  }

  if (!dc_->has_vault_access(getName(), vault))
  {
    send(QStringLiteral("You don't have permission to see %1's balance.\n").arg(owner));
    return;
  }

  if (self)
    send(QStringLiteral("You have %1 $B$5gold$R coins in your vault.\n").arg(vault->gold));
  else
    send(QStringLiteral("There are %1 $B$5gold$R coins in %2's vault.\n").arg(vault->gold).arg(owner));
}

const char *vault_usage = "Syntax: vault <list | balance> [vault owner]\n"
                          "        vault list [vault owner] details\n"
                          "        vault <put | get> <object> [vault owner]\n"
                          "        vault <deposit | withdraw> <amount>\n"
                          "        vault <access | myaccess> [name to add/remove access]\n"
                          "        vault log [vault owner]\n"
                          "        vault search [ keyword <keyword> ] | [ level <levels> ] | [ class <class> ] | ...\n";

const char *imm_vault_usage = "        vault <stats> [name]\n";

int do_vault(CharacterPtr ch, const char *args, cmd_t cmd)
{
  auto arguments = QString(args).split(' ', Qt::SkipEmptyParts);
  auto arg1 = arguments.value(0);
  auto arg2 = arguments.value(1);
  auto arg3 = arguments.value(2);

  if (ch->isPlayerObjectThief() || (ch->isPlayerGoldThief()))
  {
    ch->sendln("You're too busy running from the law!");
    return ReturnValue::eFAILURE;
  }

  if (arg1.isEmpty())
  {
    ch->send(vault_usage);
    if (ch->getLevel() > IMMORTAL)
      ch->send(imm_vault_usage);
    return ReturnValue::eSUCCESS;
  }

  if (arg2 == "clan" && ch->clan)
    arg2 = clanVName(ch->clan);

  // show the contents of your or someone elses vault
  if (u"list"_s.startsWith(arg1))
  {
    bool details = false;
    if (arg3.toLower() == "details")
      details = true;
    else if (arg2.toLower() == "details")
    {
      details = true;
      arg2.clear();
    }
    if (arg2.isEmpty())
      arg2 = ch->getName();
    ch->vault_list(arg2, details);

    // show how much gold in vault
  }
  else if (u"balance"_s.startsWith(arg1))
  {
    if (arg2.isEmpty())
      arg2 = ch->getName();
    ch->vault_balance(arg2);

    // show what vaults I have access to
  }
  else if (u"myaccess"_s.startsWith(arg1))
  {
    ch->vault_myaccess(arg2);

    // show my current access, add access, or remove access
  }
  else if (u"access"_s.startsWith(arg1))
  {
    ch->vault_access(arg2);
  }
  else if (ch->isImmortalPlayer() && u"stats"_s.startsWith(arg1))
  {
    ch->vault_stats(arg2);

    // show vault log
  }
  else if (u"log"_s.startsWith(arg1))
  {
    if (!arg2.isEmpty())
    {
      if (arg2 == clanVName(ch->clan))
      {
        auto clan = get_clan(ch);
        if (clan == nullptr)
        {
          ch->sendln("You are not a member of any clan.");
          return ReturnValue::eFAILURE;
        }

        // Clan leader or a clan member with the vaultlog right can view log.
        if ((!clan->leader.isEmpty() && clan->leader == GET_NAME(ch)) || has_right(ch, CLAN_RIGHTS_VAULTLOG))
        {
          vault_log(ch, u"clan%1"_s.arg(clan->number));
        }
        else
        {
          ch->sendln("You don't have access to view the clan's vault log.");
          return ReturnValue::eFAILURE;
        }
      }
      else if (ch->isImmortalPlayer())
      {
        vault_log(ch, arg2);
      }
      else
      {
        ch->sendln("Syntax: vault log <clan>");
        return ReturnValue::eFAILURE;
      }
    }
    else
    {
      arg2 = ch->getName();
      vault_log(ch, arg2);
    }
  }
  else if (arg1 == "search")
  {
    if (!arg2.isEmpty())
    {
      arguments.removeFirst();
      return vault_search(ch, qPrintable(arguments.join(' ')));
    }
    else
    {
      vault_search_usage(ch);
      return ReturnValue::eFAILURE;
    }
    // putting this here so that anything below it requires you to be in a safe room.
  }
  else if (!isSet(DC::getInstance()->world[ch->in_room].room_flags, SAFE))
  {
    ch->sendln("You don't feel safe enough to manage your valuables.");
    return ReturnValue::eSUCCESS;
  }
  else if (u"withdraw"_s.startsWith(arg1))
  {
    bool ok = false;
    auto amount = arg2.toULongLong(&ok);
    if (!ok)
    {
      amount = 0;
    }

    if (arg3 == "clan" && ch->clan)
    {
      arg3 = clanVName(ch->clan);
    }
    else if (arg3.isEmpty())
    {
      arg3 = ch->getName();
    }
    vault_withdraw(ch, amount, arg3);
  }
  else if (u"deposit"_s.startsWith(arg1))
  {
    bool ok = false;
    auto amount = arg2.toULongLong(&ok);
    if (!ok)
    {
      amount = 0;
    }

    if (arg3 == "clan" && ch->clan)
    {
      arg3 = clanVName(ch->clan);
    }
    else if (arg3.isEmpty())
    {
      arg3 = ch->getName();
    }
    vault_deposit(ch, amount, arg3);
  }
  else if (u"put"_s.startsWith(arg1))
  {
    if (arg3 == "clan" && ch->clan)
      arg3 = clanVName(ch->clan);
    else if (arg3.isEmpty())
      arg3 = ch->getName();

    if (arg2.isEmpty())
    {
      ch->sendln("What item would you like to place in the vault?");
      return ReturnValue::eSUCCESS;
    }

    vault_put(ch, arg2, arg3);

    // get something from your or someone elses vault
  }
  else if (u"get"_s.startsWith(arg1))
  {
    if (arg3 == "clan" && ch->clan)
      arg3 = clanVName(ch->clan);

    if (arg2.isEmpty())
    {
      ch->sendln("What item would you like to get from the vault?");
      return ReturnValue::eSUCCESS;
    }
    else if (arg3.isEmpty())
      arg3 = ch->getName();
    vault_get(ch, arg2, arg3);
  }
  else
  {
    ch->send(vault_usage);
    if (ch->getLevel() > IMMORTAL)
      ch->send(imm_vault_usage);
  }
  return ReturnValue::eSUCCESS;
}

void Character::vault_stats(QString name)
{
  vault_data *vault = {};
  vault_items_data *item;
  vault_access_data *access;
  ObjectPtr obj;
  int items = 0, weight = 0, accesses = 0, num = 0, unique = 0, count = 0, skipped = 0;
  char buf[MAX_STRING_LENGTH * 4], buf1[MAX_STRING_LENGTH];

  sprintf(buf, "###) Character Name        Gold     Items (Unique) Item Weight/Vault Weight/Vault Max Weight Access   Errors\n");
  for (vault = vault_table; vault; vault = vault->next, num++)
  {

    if (vault->owner == nullptr)
      continue; // skip 0 cause its null

    if (!name.isEmpty() && !vault->owner.isEmpty() && !vault->owner.startsWith(name))
      continue;
    count++;

    for (item = vault->items; item; item = item->next)
    {
      unique++;
      items += item->count;
      obj = item->obj ? item->obj : get_obj(item->item_vnum);
      weight += item->count * GET_OBJ_WEIGHT(obj);
    }

    for (access = vault->access; access; access = access->next)
    {
      accesses++;
    }

    snprintf(buf1, sizeof(buf1), "%3d) %-15s $B$5%10llu$R     %5d (%4d  ) %11d/%12d/%16d %6d %s\n",
             count, vault->owner.toStdString().c_str(), vault->gold, items, unique, weight, vault->weight, vault->size, accesses, weight != vault->weight ? "$5mismatch$R" : "$1    none$R");
    if ((strlen(buf1) + strlen(buf)) < MAX_STRING_LENGTH * 4)
      strcat(buf, buf1);
    else
      skipped++;

    weight = 0;
    items = 0;
    accesses = 0;
    unique = 0;
  }

  page_string(desc, buf, 1);
  send(QStringLiteral("Total Vaults: %1\n").arg(count));
  send(QStringLiteral("Not Showing: %1\n").arg(skipped));
}

void DC::reload_vaults(void)
{
  vault_data *vault, *tvault;
  vault_access_data *access, *taccess;
  vault_items_data *items, *titems;
  int num = 0;

  for (vault = vault_table; vault; vault = tvault, num++)
  {
    tvault = vault->next;

    if (vault && vault->items)
    {
      for (items = vault->items; items; items = titems)
      {
        titems = items->next;
        free(items);
      }
    }

    if (vault && vault->access)
    {
      for (access = vault->access; access; access = taccess)
      {
        taccess = access->next;
        free(access);
      }
    }

    if (vault)
      free(vault);
  }

  vault_table = {};

  load_vaults();
}

void rename_vault_owner(QString oldname, QString newname)
{
  int num = 0;

  vault_data *vault = has_vault(newname);
  if (vault)
  {
    remove_vault(newname); // free it up first..
  }

  if ((vault = has_vault(oldname)))
  {
    vault->owner = newname;
    save_vault(newname);

    logvault(QStringLiteral("Vault owner changed from '%1' to '%2'.").arg(oldname).arg(newname), newname);
  }

  if (!vault)
    return;

  for (vault_items_data *items = vault->items; items; items = items->next)
  {
    if (items->obj && isSet(items->obj->obj_flags.extra_flags, ITEM_SPECIAL))
    {
      QStringList tmp = QString(items->obj->Name()).trimmed().split(' ');
      if (tmp.length() >= 2)
      {
        tmp.pop_back();
      }
      tmp.push_back(newname);

      items->obj->Name(tmp.join(' '));
    }
  }
  save_vault(newname);

  for (vault = vault_table; vault; vault = vault->next, num++)
  {
    if (!num)
      continue; // skip 0 cause its null

    for (vault_access_data *access = vault->access; access; access = access->next)
    {
      if (oldname == access->name)
      {
        logvault(QStringLiteral("Replaced '%1' with '%2' in %3's vault access list.").arg(access->name).arg(newname).arg(vault->owner), vault->owner);
        access->name = newname;
        save_vault(vault->owner);
      }
    }
  }

  add_new_vault(newname.toStdString().c_str(), 1);
  // reload_vaults();
  remove_vault(oldname);
}

void remove_vault(QString name, BACKUP_TYPE backup)
{
  char src_filename[256];
  char dst_dir[256] = {0};
  char syscmd[512];
  struct stat statbuf;

  if (name.isEmpty())
  {
    return;
  }

  name = name.toLower();
  name[0] = name[0].toUpper();

  switch (backup)
  {
  case SELFDELETED:
    strncpy(dst_dir, "../archive/selfdeleted/", 256);
    break;
  case CONDEATH:
    strncpy(dst_dir, "../archive/condeath/", 256);
    break;
  case ZAPPED:
    strncpy(dst_dir, "../archive/zapped/", 256);
    break;
  case NONE:
    break;
  default:
    logf(108, DC::LogChannel::LOG_GOD, "remove_vault passed invalid BACKUP_TYPE %d for %s.", backup,
         qPrintable(name));
    break;
  }

  snprintf(src_filename, 256, "%s/%c/%s.vault", VAULT_DIR, name.at(0).toLatin1(), qPrintable(name));

  if (0 == stat(src_filename, &statbuf))
  {
    if (dst_dir[0] != 0)
    {
      snprintf(syscmd, 512, "mv -f %s %s", src_filename, dst_dir);
      system(syscmd);
    }
    else
    {
      unlink(src_filename);
    }
  }

  snprintf(src_filename, 256, "%s/%c/%s.vault.backup", VAULT_DIR, name[0].toLatin1(), qPrintable(name));

  if (0 == stat(src_filename, &statbuf))
  {
    if (dst_dir[0] != 0)
    {
      snprintf(syscmd, 512, "mv -f %s %s", src_filename, dst_dir);
      system(syscmd);
    }
    else
    {
      unlink(src_filename);
    }
  }

  snprintf(src_filename, 256, "%s/%c/%s.vault.log", VAULT_DIR, name[0].toLatin1(), qPrintable(name));

  if (0 == stat(src_filename, &statbuf))
  {
    if (dst_dir[0] != 0)
    {
      snprintf(syscmd, 512, "mv -f %s %s", src_filename, dst_dir);
      system(syscmd);
    }
    else
    {
      unlink(src_filename);
    }
  }

  remove_vault_accesses(qPrintable(name));

  vault_data *vault, *next_vault, *prev_vault = {};
  vault_items_data *items, *titems;
  vault_access_data *access, *taccess;

  char buf[MAX_INPUT_LENGTH];
  char h[MAX_INPUT_LENGTH];

  snprintf(h, sizeof(h), "cat %s| grep -iv '^%s$' > %s", qPrintable(VAULT_INDEX_FILE), qPrintable(name), qPrintable(VAULT_INDEX_FILE_TMP));
  system(h);
  unlink(qPrintable(VAULT_INDEX_FILE));
  rename(qPrintable(VAULT_INDEX_FILE_TMP), qPrintable(VAULT_INDEX_FILE));
  snprintf(buf, sizeof(buf), "Deleting %s's vault.", qPrintable(name));
  logentry(buf, ANGEL, DC::LogChannel::LOG_VAULT);

  if (!(vault = has_vault(name)))
    return;

  if (vault && vault->items)
  {
    for (items = vault->items; items; items = titems)
    {
      titems = items->next;
      if (items->obj)
        extract_obj(items->obj);
      free(items);
    }
  }

  if (vault && vault->access)
  {
    for (access = vault->access; access; access = taccess)
    {
      taccess = access->next;
      free(access);
    }
  }

  for (vault = vault_table; vault; vault = next_vault)
  {
    next_vault = vault->next;
    if (!vault || vault->owner.isEmpty())
      continue;

    if (vault->owner == name)
    {
      if (vault == vault_table)
        vault_table = vault->next;
      else
        prev_vault->next = vault->next;
      free(vault);
      vault = {};
      total_vaults--;
      return;
    }
    prev_vault = vault;
  }
}

void DC::testing_load_vaults(void)
{
  vault_data *vault;
  vault_access_data *access;
  vault_items_data *items;
  ObjectPtr obj = {};
  struct stat statbuf = {};
  int vnum = 0, full = 0, count = 0;
  quint64 gold = 0;
  bool saveChanges = false;
  QString buffer;

  QFile vault_index_file(VAULT_INDEX_FILE);
  if (!vault_index_file.open(QIODeviceBase::ReadOnly | QIODeviceBase::Text))
  {
    logentry(QStringLiteral("boot_vaults: could not open vault index file, probably doesn't exist."));
    return;
  }
  QTextStream vault_index_stream(&vault_index_file);
  while (!vault_index_stream.atEnd() && vault_index_stream.readLine() != "$")
  {
    total_vaults++;
  }
  vault_index_stream.seek(0);

  logentry(QStringLiteral("load_vaults: found [%1] player vaults to read.").arg(total_vaults));
  if (total_vaults)
  {
    CREATE(vault_table, vault_data, total_vaults);
  }

  QString line = vault_index_stream.readLine();
  while (line != "$")
  {
    saveChanges = false;

    if (!line.isEmpty())
    {
      line[0] = line[0].toUpper();
    }

    QString fname = QStringLiteral("../vaults/%1/%2.vault").arg(line[0]).arg(line);
    QFile vault_file(fname);
    if (!vault_file.open(QIODeviceBase::ReadOnly | QIODeviceBase::Text))
    {
      logentry(QStringLiteral("boot_vaults: unable to open file [%1].").arg(fname), IMMORTAL, DC::LogChannel::LOG_BUG);
      line = vault_index_stream.readLine();
      continue;
    }
    else
    {
      // sprintf(buf, "boot_vaults: sucessfully opened file [%s].", fname.toStdString().c_str());
      //       logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
    }
    QTextStream vault_file_stream(&vault_file);
    CREATE(vault, vault_data, 1);

    vault->owner = line;
    vault->size = VAULT_BASE_SIZE;
    vault->gold = 0;
    vault->weight = 0;
    vault->access = {};
    vault->items = {};
    vault->next = {};

    QString type;
    qDebugQTextStreamLine(vault_file_stream, "load_vaults() before reading type");
    vault_file_stream >> type;
    while (type != '$')
    {
      QString value;
      unsigned int size{};
      switch (type[0].toLatin1())
      {
      case 'S':
        vault_file_stream >> vault->size >> Qt::ws;
        vault->size = MIN(vault->size, VAULT_MAX_SIZE);
        break;
      case 'G':
        vault_file_stream >> vault->gold >> Qt::ws;
        break;
      case 'O':
        vault_file_stream >> vnum >> count >> full >> Qt::ws;

        CREATE(items, vault_items_data, 1);

        if (!full)
        {
          obj = get_obj(vnum);
          items->obj = {};
        }
        else
        {
          // We discard the line #VNUM
          vault_file_stream.readLine();
          obj = read_object(vnum, vault_file_stream, true);
          items->obj = obj;
        }

        if (!obj)
        {
          if (full)
          {
            // Skip the rest of the full item
            while (type != 'S')
            {
              QString buffer = vault_file_stream.readLine();
              if (vault_file_stream.atEnd() || buffer.isEmpty())
              {
                break;
              }

              type = buffer[0].toLatin1();
            }
          }

          logentry(QStringLiteral("boot_vaults: bad item vnum (#%1) in vault: %2").arg(vnum).arg(vault->owner), IMMORTAL, DC::LogChannel::LOG_BUG);
          saveChanges = true;
        }
        else
        {
          vault->weight += (GET_OBJ_WEIGHT(obj) * count);
          items->item_vnum = vnum;
          items->count = count;
          items->next = vault->items;
          vault->items = items;
          /*
          sprintf(buf, "boot_vaults: got item [%s(%d)(%d)(%d)] from file [%s].", GET_OBJ_SHORT(obj), GET_OBJ_VNUM(obj), count, vnum, fname.toStdString().c_str());
          if (items->obj && ((items->obj->obj_flags.wear_flags != get_obj(vnum)->obj_flags.wear_flags) ||
                             (items->obj->obj_flags.size != get_obj(vnum)->obj_flags.size) || (items->obj->obj_flags.eq_level != get_obj(vnum)->obj_flags.eq_level)))
            logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
          */
        }
        break;
      case 'A':
        qDebugQTextStreamLine(vault_file_stream, "load_vaults(), before type A vault_file_stream >> value");
        vault_file_stream >> value >> Qt::ws;

        if (!value.isEmpty() && !stat(QStringLiteral("%1/%2/%3").arg(SAVE_DIR).arg(value[0]).arg(value).toStdString().c_str(), &statbuf))
        {
          CREATE(access, vault_access_data, 1);
          access->name = value;
          access->next = vault->access;
          vault->access = access;
          // sprintf(buf, "boot_vaults: got access [%s] from file [%s].", access->name, filename);
          //         logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
        }
        else
        {
          logvault(QStringLiteral("Invalid access entry found. Removing %1's access to %2.").arg(value).arg(vault->owner), vault->owner);
          saveChanges = true;
        }

        break;
      default:
        logentry(QStringLiteral("boot_vaults: unknown type [%1] in file [%2].").arg(type).arg(fname), IMMORTAL, DC::LogChannel::LOG_BUG);
        break;
      }

      vault_file_stream >> type;
    }

    vault->next = vault_table;
    vault_table = vault;

    if (saveChanges)
    {
      logf(IMMORTAL, DC::LogChannel::LOG_BUG, "boot_vaults: Saving changes to %s's vault.", vault->owner.toStdString().c_str());
      save_vault(vault->owner);
    }

    line = vault_index_stream.readLine();
  }
}

void Character::add_vault_access(QString name, vault_data *vault)
{
  vault_access_data *access;
  class Connection d;

  if (!name.isEmpty())
    name[0] = name[0].toUpper();

  if (name == getName())
  {
    sendln("Don't be a moron, you already have access.");
    return;
  }

  // must be done to clear out "d" before it is used

  if (!get_pc(name))
    if (!(dc_->load_char_obj(&d, name)))
    {
      sendln("You can't give access to someone who doesn't exist.");
      return;
    }

  if (dc_->has_vault_access(name, vault))
  {
    sendln("That person already has access to your vault.");
    if (d.character)
      free_char(d.character, Trace("add_vault_access 1"));
    return;
  }

  send(QStringLiteral("%1 now has access to your vault.\n").arg(name));
  CREATE(access, vault_access_data, 1);
  access->name = name;
  access->next = vault->access;
  vault->access = access;

  save_char_obj();
  if (d.character)
    free_char(d.character, Trace("add_vault_access 2"));
}

void DC::load_vaults(void)
{
  vault_data *vault;
  vault_access_data *access;
  vault_items_data *items;
  ObjectPtr obj = {};
  struct stat statbuf = {};
  FILEPtr fl, index;
  int vnum = 0, full = 0, count = 0;
  quint64 gold = 0;
  char value[128] = {}, line[128] = {}, buf[MAX_STRING_LENGTH] = {}, filename[MAX_INPUT_LENGTH] = {}, type[128] = {}, tmp[10] = {};
  bool saveChanges = false;
  char src_filename[256] = {};

  if (!(index = dc_fopen(VAULT_INDEX_FILE, "r")))
  {
    return;
  }
  dc_fscanf(index, "%s\n", line);
  while (*line != '$')
  {
    total_vaults++;
    logverbose(QStringLiteral("%1 - %2").arg(total_vaults).arg(line));
    dc_fscanf(index, "%s\n", line);
  }

  logverbose(QStringLiteral("boot_vaults: found [%1] player vaults to read.").arg(total_vaults));

  if (total_vaults)
    CREATE(vault_table, vault_data, total_vaults);

  if (!(index = dc_fopen(VAULT_INDEX_FILE, "r")))
  {
    logentry(QStringLiteral("boot_vaults: could not open vault index file, probably doesn't exist."), IMMORTAL, DC::LogChannel::LOG_BUG);
    return;
  }

  dc_fscanf(index, "%s\n", line);
  while (*line != '$')
  {
    saveChanges = false;

    *line = UPPER(*line);
    sprintf(filename, "../vaults/%c/%s.vault", UPPER(*line), line);
    if (!(fl = dc_fopen(filename, "r")))
    {
      sprintf(buf, "boot_vaults: unable to open file [%s].", filename);
      logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
      dc_fscanf(index, "%s\n", line);
      continue;
    }
    else
    {
      sprintf(buf, "boot_vaults: sucessfully opened file [%s].", filename);
      //      logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
    }

    CREATE(vault, vault_data, 1);

    vault->owner = str_dup(line);
    vault->size = VAULT_BASE_SIZE;
    vault->gold = 0;
    vault->weight = 0;
    vault->access = {};
    vault->items = {};
    vault->next = {};

    get_line(fl, type);
    while (*type != '$')
    {
      switch (*type)
      {
      case 'S':
        sscanf(type, "%s %d", tmp, &vnum);
        vnum = MIN(vnum, VAULT_MAX_SIZE);
        vault->size = vnum;

        /*
        if (vault->size > 2000) {
            logf(IMMORTAL, DC::LogChannel::LOG_BUG, "boot_vaults: buggy vault size of %d on %s.", vault->size, vault->owner);

            FILEPtr oldfl;
            char oldfname[MAX_INPUT_LENGTH], oldtype[MAX_INPUT_LENGTH];

            sprintf(oldfname, "../vaults.old/%c/%s.vault", UPPER(*line), line);
            if(!(oldfl = dc_fopen(oldfname, "r"))) {
          sprintf(buf, "boot_vaults: unable to open file [%s].", oldfname);
          logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
            } else {
          get_line(oldfl, oldtype);

          if (*oldtype == 'S') {
              sscanf(oldtype, "%s %d", tmp, &vnum);
              vault->size = vnum;
              logf(IMMORTAL, DC::LogChannel::LOG_BUG, "boot_vaults: Setting %s's vault size to %d.", vault->owner, vault->size);
              saveChanges = true;
          }


            }
        }
        */

        break;
      case 'G':
        sscanf(type, "%s %llu", tmp, &gold);
        vault->gold = gold;
        break;
      case 'O':
        if (sscanf(type, "%s %d %d %d", tmp, &vnum, &count, &full) == 4)
        {
          ;
        }
        else
        {
          sprintf(buf, "boot_vaults: Bad 'O' option in file [%s]: %s\n", filename, type);
          logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
          break;
        }

        CREATE(items, vault_items_data, 1);

        if (!full)
        {
          obj = get_obj(vnum);
          items->obj = {};
        }
        else
        {
          char tmp[MAX_INPUT_LENGTH];
          get_line(fl, tmp);
          obj = read_object(vnum, fl, true);
          items->obj = obj;
        }

        if (!obj)
        {
          if (full)
          {
            // Skip the rest of the full item
            while (strcmp(type, "S") != 0)
            {
              get_line(fl, type);
            }
          }

          snprintf(buf, sizeof(buf), "boot_vaults: bad item vnum (#%d) in vault: %s", vnum,
                   vault->owner.toStdString().c_str());
          logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
          saveChanges = true;
        }
        else
        {
          vault->weight += (GET_OBJ_WEIGHT(obj) * count);
          items->item_vnum = vnum;
          items->count = count;
          items->next = vault->items;
          vault->items = items;
          /*
          sprintf(buf, "boot_vaults: got item [%s(%d)(%d)(%d)] from file [%s].", GET_OBJ_SHORT(obj), GET_OBJ_VNUM(obj), count, vnum, fname);
          if (items->obj && ((items->obj->obj_flags.wear_flags != get_obj(vnum)->obj_flags.wear_flags) ||
                             (items->obj->obj_flags.size != get_obj(vnum)->obj_flags.size) || (items->obj->obj_flags.eq_level != get_obj(vnum)->obj_flags.eq_level)))
            logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
          */
        }
        break;
      case 'A':
        sscanf(type, "%s %s", tmp, value);

        // Confirm if the character exists before giving it access to this vault
        snprintf(src_filename, 256, "%s/%c/%s", SAVE_DIR, value[0], value);

        if (0 == stat(src_filename, &statbuf))
        {
          CREATE(access, vault_access_data, 1);
          access->name = str_dup(value);
          access->next = vault->access;
          vault->access = access;
          snprintf(buf, sizeof(buf), "boot_vaults: got access [%s] from file [%s].", qPrintable(access->name), filename);
          //        logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
        }
        else
        {
          snprintf(buf, sizeof(buf), "Invalid access entry found. Removing %s's access to %s.", value, vault->owner.toStdString().c_str());
          logvault(buf, vault->owner);
          saveChanges = true;
        }
        break;
      default:
        sprintf(buf, "boot_vaults: unknown type in file [%s].", filename);
        logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
        break;
      }
      get_line(fl, type);
    }

    vault->next = vault_table;
    vault_table = vault;

    if (saveChanges)
    {
      logf(IMMORTAL, DC::LogChannel::LOG_BUG, "boot_vaults: Saving changes to %s's vault.", vault->owner.toStdString().c_str());
      save_vault(vault->owner);
    }

    dc_fscanf(index, "%s\n", line);
  }
}

void Character::remove_vault_access(QString name, vault_data *vault)
{
  name = name.toLower();
  if (!name.isEmpty())
  {
    name[0] = name[0].toUpper();
  }

  if (name == getName())
  {
    sendln("You can't remove your own access.");
    return;
  }

  if (!dc_->has_vault_access(name, vault))
  {
    sendln("That person doesn't have access to your vault.");
    return;
  }

  send(QStringLiteral("%1 no longer has access to your vault.\n").arg(name));
  access_remove(name, vault);
  save_char_obj();
}

void remove_vault_accesses(QString name)
{
  vault_data *vault;
  vault_access_data *access, *next_access;
  int num = 0;

  for (vault = vault_table; vault; vault = vault->next, num++)
  {
    if (!num)
      continue; // skip 0 cause its null

    for (access = vault->access; access; access = next_access)
    {
      next_access = access->next;
      if (name == access->name)
      {
        logvault(QStringLiteral("Removed %1's access to %2's vault.").arg(name).arg(vault->owner), vault->owner);
        access_remove(name, vault);
        save_vault(vault->owner);
      }
    }
  }
}

void access_remove(QString name, vault_data *vault)
{
  vault_access_data *access, *next_access, *prev_access = {};

  for (access = vault->access; access; access = next_access)
  {
    next_access = access->next;

    if (name == access->name)
    {
      if (access == vault->access)
        vault->access = access->next;
      else if (prev_access != nullptr)
      {
        prev_access->next = access->next;
      }

      free(access);
      access = {};
      break;
    }
    prev_access = access;
  }
}

QString clanVName(quint64 clan_id)
{
  return QStringLiteral("Clan%1").arg(clan_id);
}

bool DC::has_vault_access(CharacterPtr ch, vault_data *vault)
{
  if (ch == nullptr)
  {
    return false;
  }

  if (ch->getLevel() >= 108)
  {
    return true;
  }

  if (ch->getName() == vault->owner)
  {
    return true;
  }

  if (ch->clan && get_clan(ch->clan) && vault->owner == clanVName(ch->clan) && has_right(ch, CLAN_RIGHTS_VAULT))
  {
    return true;
  }

  // its not their vault so check all the access lines
  for (vault_access_data *access = vault->access; access; access = access->next)
  {
    if (ch->getName() == access->name)
    {
      return true;
    }
  }

  return false;
}

bool DC::has_vault_access(QString name, vault_data *vault)
{
  Connection d{};
  CharacterPtr ch = get_pc(name);

  if (!ch)
  {
    if (!(load_char_obj(&d, name)))
    {
      return false;
    }
    ch = d.character;
  }

  auto ch_has_vault_access = has_vault_access(ch, vault);
  if (d.character)
  {
    free_char(d.character, Trace("add_vault_access 2"));
  }
  return ch_has_vault_access;
}

vault_items_data *get_unique_item_in_vault(vault_data *vault, const char *object, int num)
{
  vault_items_data *items;
  ObjectPtr obj;
  int i = 1;

  for (items = vault->items; items; items = items->next)
  {
    obj = items->obj ? items->obj : get_obj(items->item_vnum);
    if (obj && isexact(object, obj->Name()))
    {
      if (i == num)
        return items;
      else
        i++;
    }
  }

  return 0;
}

ObjectPtr get_unique_obj_in_vault(vault_data *vault, const char *object, int num)
{
  vault_items_data *items;
  ObjectPtr obj;
  int i = 1;

  for (items = vault->items; items; items = items->next)
  {
    obj = items->obj ? items->obj : get_obj(items->item_vnum);
    //    obj = get_obj(items->item_vnum);
    if (obj && isexact(object, obj->Name()))
    {
      if (i == num)
        return obj;
      else
        i++;
    }
  }

  return 0;
}

vault_items_data *get_item_in_vault(vault_data *vault, const char *object, int num)
{
  vault_items_data *items;
  ObjectPtr obj;
  int i = 1, j;

  for (items = vault->items; items; items = items->next)
  {
    obj = items->obj ? items->obj : get_obj(items->item_vnum);
    //    obj = get_obj(items->item_vnum);
    if (obj && isexact(object, obj->Name()))
    {
      if (i == num)
        return items;
      else
      {
        for (j = 1; j <= items->count; j++)
          if (isexact(object, obj->Name()))
          {
            if (i == num)
              return items;
            else
              i++;
          }
      }
    }
  }

  return 0;
}

ObjectPtr get_obj_in_vault(vault_data *vault, QString object, int num)
{
  vault_items_data *items;
  ObjectPtr obj;
  int i = 1, j;

  for (items = vault->items; items; items = items->next)
  {
    obj = items->obj ? items->obj : get_obj(items->item_vnum);
    //    obj = get_obj(items->item_vnum);
    if (obj && isexact(object, obj->Name()))
    {
      if (i == num)
        return obj;
      else
      {
        for (j = 1; j <= items->count; j++)
          if (i == num)
            return obj;
          else
            i++;
      }
    }
  }

  return 0;
}

ObjectPtr exists_in_vault(vault_data *vault, ObjectPtr obj)
{
  vault_items_data *items;
  if (!obj)
    return 0;
  for (items = vault->items; items; items = items->next)
  {
    if (items->obj == obj)
      return obj;
  }

  return 0;
}

void vault_get(CharacterPtr ch, QString object, QString owner)
{
  QString sbuf;
  char obj_list[50][100];
  ObjectPtr obj, tmp_obj;
  vault_items_data *items;
  vault_data *vault;
  int self = 0, i;

  if (!owner.isEmpty())
  {
    owner = owner.toLower();
    owner[0] = owner[0].toUpper();
  }

  if (owner == GET_NAME(ch))
    self = 1;

  if (!(vault = has_vault(owner)))
  {
    if (self)
      ch->send("You don't have a vault.\n");
    else
      ch->send(QStringLiteral("%1 doesn't have a vault.\n").arg(owner));
    return;
  }

  if (!ch->getDC()->has_vault_access(GET_NAME(ch), vault))
  {
    ch->send(QStringLiteral("You don't have permission to take %1's stuff.\n").arg(owner));
    return;
  }

  QStringList namelist = object.trimmed().split('.');

  QString prefix;
  int num = 1;
  if (namelist.length() > 1)
  {
    prefix = namelist.at(0);

    bool ok = false;
    num = prefix.toInt(&ok);
    if (ok)
    {
      prefix = {};
    }
    object = namelist.at(1);
  }
  else
  {
    object = namelist.at(0);
  }

  if (object == "all")
  {
    bool ioverload = false;
    for (items = vault->items, i = 0; items; items = items->next)
    {
      obj = items->obj ? items->obj : get_obj(items->item_vnum);
      if (obj == 0)
        continue;

      for (int j = 0; j < items->count; j++, i++)
      {
        strncpy(obj_list[i], qPrintable(fname(obj->Name())), sizeof(obj_list[i]));
        if (i > 49)
        {
          ch->send("You can only take out 50 items at a time.\n");
          ioverload = true;
          break;
        }
        if (IS_CARRYING_N(ch) + i > CAN_CARRY_N(ch))
        {
          ioverload = true;
          break;
        }
      }
      if (ioverload)
        break;
    }
    int amount = i;
    for (i = 0; i < amount; i++)
      vault_get(ch, obj_list[i], owner);
    return;
  }
  else if (prefix == "all")
  {
    num = 0; // count the number of items that match that keyword so we know how many to get
    for (items = vault->items; items; items = items->next)
    {
      obj = items->obj ? items->obj : get_obj(items->item_vnum);
      //    obj = get_obj(items->item_vnum);
      if (obj == 0)
        continue;

      if (isexact(object, obj->Name()))
        num += items->count;
    }

    if (!num)
    {
      ch->send("There is nothing like that in the vault.\n");
      return;
    }

    // start at end of the list and get each item all the way back to the first one.
    for (i = num; i > 0; i--)
    {
      vault_get(ch, object, owner);
    }
    return;
  }
  else
  {

    if (!(obj = get_obj_in_vault(vault, object, num)))
    {
      ch->sendln("There is nothing like that in the vault.");
      return;
    }

    if (isSet(obj->obj_flags.more_flags, ITEM_UNIQUE) && search_char_for_item(ch, obj->vnum_, false))
    {
      ch->sendln("Why would you want another one of those?");
      return;
    }

    if (!self && (isSet(obj->obj_flags.more_flags, ITEM_NO_TRADE) || isSet(obj->obj_flags.extra_flags, ITEM_SPECIAL)) && !ch->isImmortalPlayer())
    {
      ch->sendln("That item seems to be bound to the vault.");
      return;
    }

    if ((IS_CARRYING_W(ch) + GET_OBJ_WEIGHT(obj)) > CAN_CARRY_W(ch))
    {
      ch->sendln("You cannot hold any more.");
      if (!ch->isImmortalPlayer())
        return;
      else
        ch->sendln("But since you're an immortal, you get it anyway.");
    }

    if (IS_CARRYING_N(ch) + 1 > CAN_CARRY_N(ch))
    {
      ch->sendln("You cannot carry any more items.");
      return;
    }

    sbuf = QStringLiteral("%1 removed %2(v%3) from %4's vault.").arg(ch->getName()).arg(GET_OBJ_SHORT(obj)).arg(QString::number(GET_OBJ_VNUM(obj))).arg(owner);
    logvault(sbuf, owner);
    act(sbuf, ch, 0, 0, TO_ROOM, GODS);
    ch->send(QStringLiteral("%1 has been removed from the vault.\n").arg(GET_OBJ_SHORT(obj)));

    item_remove(obj, vault);

    if (!fullSave(obj))
      tmp_obj = clone_object(GET_OBJ_VNUM(obj));
    else
    {
      tmp_obj = clone_object(GET_OBJ_VNUM(obj));
      copySaveData(tmp_obj, obj);

      if (verify_item(&tmp_obj))
      {
        copySaveData(tmp_obj, obj);
      }

      // Jared: Removed for the time being because the item is still
      // used elsewhere
      //      if (!exists_in_vault(vault, obj))
      // extract_obj(obj);
    }
    obj_to_char(tmp_obj, ch);
  }

  save_vault(owner);
  ch->save_char_obj();
}

void item_add(int vnum, vault_data *vault)
{
  if (vnum == -1)
  {
    produce_coredump();
    return;
  }

  vault_items_data *item;

  for (item = vault->items; item; item = item->next)
  {
    if (item->item_vnum == vnum && !item->obj)
    {
      item->count++;
      vault->weight += GET_OBJ_WEIGHT(get_obj(vnum));
      return;
    }
  }

  CREATE(item, vault_items_data, 1);
  item->item_vnum = vnum;
  item->count = 1;
  item->next = vault->items;
  vault->items = item;

  vault->weight += GET_OBJ_WEIGHT(get_obj(vnum));
}

void item_add(ObjectPtr obj, vault_data *vault)
{
  vault_items_data *item;
  int vnum = GET_OBJ_VNUM(obj);

  remove_from_object_list(obj);
  for (item = vault->items; item; item = item->next)
  {
    if (item->item_vnum == vnum && item->obj && fullItemMatch(item->obj, obj))
    {
      item->count++;
      vault->weight += GET_OBJ_WEIGHT(obj);
      return;
    }
  }

  CREATE(item, vault_items_data, 1);
  item->obj = obj;
  item->item_vnum = vnum;
  item->count = 1;
  item->next = vault->items;
  vault->items = item;

  vault->weight += GET_OBJ_WEIGHT(obj);
}

void item_remove(ObjectPtr obj, vault_data *vault)
{
  vault_items_data *item, *next_item, *prev_item = {};
  int vnum = GET_OBJ_VNUM(obj);

  for (item = vault->items; item; item = next_item)
  {
    next_item = item->next;
    if ((!fullSave(obj) && (!item->obj || !fullSave(item->obj)) && item->item_vnum == vnum) ||
        (item->obj && fullItemMatch(obj, item->obj)))
    {
      if (item->count > 1)
      {
        item->count--;
        vault->weight -= GET_OBJ_WEIGHT(get_obj(vnum));
        return;
      }
      else if (item == vault->items)
        vault->items = item->next;
      else if (prev_item != nullptr)
      {
        prev_item->next = item->next;
      }

      free(item);
      item = {};
      vault->weight -= GET_OBJ_WEIGHT(get_obj(vnum));
      return;
    }
    prev_item = item;
  }
}

int search_vault_by_vnum(int vnum, vault_data *vault)
{
  vault_items_data *items;

  for (items = vault->items; items; items = items->next)
    if (items && items->item_vnum && items->item_vnum == vnum)
      return 1;

  return 0;
}

void vault_deposit(CharacterPtr ch, gold_t amount, QString owner)
{
  if (!ch)
    return;

  bool self;
  if (owner.isEmpty())
  {
    owner = ch->getName();
    self = true;
  }
  else
  {
    owner = owner.toLower();
    owner[0] = owner[0].toUpper();
    self = false;
  }

  auto vault = has_vault(owner);
  if (!vault)
  {
    if (self)
      ch->send(u"You don't have a vault.\n"_s);
    else
      ch->send(u"%1 doesn't have a vault.\n"_s.arg(owner));
    return;
  }

  if (!ch->getDC()->has_vault_access(GET_NAME(ch), vault))
  {
    ch->send(QStringLiteral("You don't have permission to put $B$5gold$R in %1's vault.\n").arg(owner));
    return;
  }

  auto max_amount = MIN(ch->getGold(), VAULT_MAX_DEPWITH);
  if (!max_amount)
  {
    ch->send("You don't have any $B$5gold$R to deposit.\n");
    return;
  }

  if (!ch->getGold() || !amount || amount > max_amount)
  {
    ch->send(QStringLiteral("Valid amounts are from 1 to %1 $B$5gold$R.\n").arg(max_amount));
    return;
  }

  if (ch->getGold() >= amount)
  {
    vault->gold += amount;
    ch->removeGold(amount);
    ch->save_char_obj();
    save_vault(owner);

    logvault(QStringLiteral("%1 added %2 gold to %3's vault.").arg(GET_NAME(ch)).arg(amount).arg(owner), owner);
    ch->send(QStringLiteral("You deposit %1 $B$5gold$R into the vault. Its new balance is %2 $B$5gold$R.\nYou have %3 $B$5gold$R left on you.\n").arg(amount).arg(vault->gold).arg(ch->getGold()));
  }
  else
  {
    ch->send(QStringLiteral("But you only have %1 $B$5gold$R coins!\n").arg(ch->getGold()));
  }
}

void vault_withdraw(CharacterPtr ch, gold_t amount, QString owner)
{
  if (!ch)
    return;

  bool self;
  if (owner.isEmpty())
  {
    owner = ch->getName();
    self = true;
  }
  else
  {
    owner = owner.toLower();
    owner[0] = owner[0].toUpper();
    self = false;
  }

  auto vault = has_vault(owner);
  if (!vault)
  {
    if (self)
      ch->send("You don't have a vault.\n");
    else
      ch->send(QStringLiteral("%1 doesn't have a vault.\n").arg(owner));
    return;
  }

  if (!ch->getDC()->has_vault_access(GET_NAME(ch), vault))
  {
    ch->send(QStringLiteral("You don't have permission to put $B$5gold$R in %1's vault.\n").arg(owner));
    return;
  }

  if (!vault->gold)
  {
    ch->send(QStringLiteral("There's no gold in the vault.\n"));
    return;
  }

  auto max_amount = MIN(vault->gold, VAULT_MAX_DEPWITH);
  if (amount < 1 || amount > max_amount)
  {
    ch->send(QStringLiteral("Valid amounts are from 1 to %1 $B$5gold$R.\n").arg(max_amount));
    return;
  }

  if (vault->gold >= (quint64)amount)
  {
    /*    if (amount + ch->getGold() > 2000000000) {
          ch->send("You can't hold that much gold.  The most you could get is %ld.\n", 2000000000 - ch->getGold());
          return;
        }*/
    vault->gold -= amount;
    ch->addGold(amount);
    ch->save_char_obj();
    save_vault(owner);
    logvault(QStringLiteral("%1 removed %2 gold from %3's vault.").arg(GET_NAME(ch)).arg(amount).arg(owner), owner);
    ch->send(QStringLiteral("You withdraw %1 $B$5gold$R from the vault. Its new balance is %2 $B$5gold$R.\nYou have %3 $B$5gold$R left on you.\n").arg(amount).arg(vault->gold).arg(ch->getGold()));
  }
  else
  {
    ch->send(QStringLiteral("The vault only has %1 $B$5gold$R coins in it!\n").arg(vault->gold));
  }
}

int can_put_in_vault(ObjectPtr obj, int self, vault_data *vault, CharacterPtr ch)
{
  //  ObjectPtr tmp_obj;

  if (GET_OBJ_VNUM(obj) == -1)
  {
    ch->send(QStringLiteral("%1 is hardly worth saving.\n").arg(GET_OBJ_SHORT(obj)));
    return 0;
  }

  if (GET_OBJ_VNUM(obj) == 393)
  { // no potatoes in the vaults
    ch->send("It would rot. EWW!\n");
    return 0;
  }

  if (isSet(obj->obj_flags.more_flags, ITEM_UNIQUE) && search_vault_by_vnum(GET_OBJ_VNUM(obj), vault))
  { // Uniques
    ch->send(QStringLiteral("Why would you need another %1?\n").arg(GET_OBJ_SHORT(obj)));
    return 0;
  }

  if (isSet(obj->obj_flags.extra_flags, ITEM_SPECIAL) && !self)
  { // GL
    ch->send(QStringLiteral("%1 is far too valuable to place in someone else's vault.\n").arg(GET_OBJ_SHORT(obj)));
    return 0;
  }

  if (!self && isSet(obj->obj_flags.more_flags, ITEM_NO_TRADE) && !ch->isImmortalPlayer())
  { // no_trade
    ch->send(QStringLiteral("%1 seems bound to you.\n").arg(GET_OBJ_SHORT(obj)));
    return 0;
  }

  if (isSet(obj->obj_flags.extra_flags, ITEM_NODROP))
  { // cursed
    ch->send(QStringLiteral("%1 is stuck! Ack!.\n").arg(GET_OBJ_SHORT(obj)));
    return 0;
  }

  if (isSet(obj->obj_flags.extra_flags, ITEM_NOSAVE) || isSet(obj->obj_flags.more_flags, ITEM_24H_SAVE))
  { // nosave
    ch->send(QStringLiteral("%1 doesn't seem to be a permanent part of the world.\n").arg(GET_OBJ_SHORT(obj)));
    return 0;
  }

  if (ARE_CONTAINERS(obj) && obj->contains)
  { // non-empty containers
    ch->send(QStringLiteral("%1 needs to be emptied first.\n").arg(GET_OBJ_SHORT(obj)));
    return 0;
  }

  if ((GET_OBJ_WEIGHT(obj) + vault->weight) > vault->size)
  { // vault is full
    ch->send(QStringLiteral("You can't seem to stuff %1 in the vault.  Its too big!\n").arg(GET_OBJ_SHORT(obj)));
    return 0;
  }
  if (obj->obj_flags.timer > 0)
  {
    ch->send(QStringLiteral("%1 cannot be placed in the vault right now.\n").arg(GET_OBJ_SHORT(obj)));
    return 0;
  }

  return 1;
}

void vault_put(CharacterPtr ch, QString object, QString owner)
{
  if (!ch)
    return;

  ObjectPtr obj, tmp_obj;
  vault_data *vault;
  char buf[MAX_INPUT_LENGTH];
  int self = 0;

  if (!owner.isEmpty())
  {
    owner = owner.toLower();
    owner[0] = owner[0].toUpper();
  }

  if (owner == GET_NAME(ch))
  {
    self = 1;
  }

  if (!(vault = has_vault(owner)))
  {
    if (self)
      ch->send("You don't have a vault.\n");
    else
      ch->send(QStringLiteral("%1 doesn't have a vault.\n").arg(owner));
    return;
  }

  if (!ch->getDC()->has_vault_access(GET_NAME(ch), vault))
  {
    ch->send(QStringLiteral("You don't have permission to put things in %1's vault.\n").arg(owner));
    return;
  }

  if (object == "all")
  {
    for (obj = ch->carrying; obj; obj = tmp_obj)
    {
      tmp_obj = obj->next_content;
      if (!can_put_in_vault(obj, self, vault, ch))
        continue;

      if ((GET_OBJ_WEIGHT(obj) + vault->weight) > vault->size)
      {
        ch->send(QStringLiteral("%1 won't fit in the vault!\n").arg(GET_OBJ_SHORT(obj)));
        continue;
      }

      QString buffer;
      if (!ch->isImmortalPlayer())
        buffer = QStringLiteral("%1 added %2 to %3's vault.").arg(GET_NAME(ch)).arg(GET_OBJ_SHORT(obj)).arg(owner);
      else
        buffer = QStringLiteral("%1 added %2[%3] to %4's vault.").arg(GET_NAME(ch)).arg(GET_OBJ_SHORT(obj)).arg(GET_OBJ_VNUM(obj)).arg(owner);

      logvault(buffer, owner);
      ch->send(QStringLiteral("%1 has been placed in the vault.\n").arg(GET_OBJ_SHORT(obj)));

      QString sbuf;
      QString ssin_string;
      QTextStream ssin(&ssin_string);
      ssin << GET_OBJ_VNUM(obj);

      sbuf = GET_NAME(ch);
      sbuf += " added ";
      sbuf += GET_OBJ_SHORT(obj);
      sbuf += "[";
      if (ssin.string())
        sbuf += *ssin.string();
      sbuf += "] to ";
      sbuf += owner;
      sbuf += "'s vault.";

      act(sbuf, ch, 0, 0, TO_ROOM, GODS);

      if (!fullSave(obj) && GET_OBJ_VNUM(obj) > 0)
      {
        item_add(GET_OBJ_VNUM(obj), vault);
        extract_obj(obj);
      }
      else
      {
        obj_from_char(obj);
        item_add(obj, vault);
      }
    }
  }
  else if (object.startsWith("all."))
  {
    object.remove(0, 4);
    for (obj = ch->carrying; obj; obj = tmp_obj)
    {
      tmp_obj = obj->next_content;
      if (!isexact(object, obj->Name()))
        continue;
      if (!can_put_in_vault(obj, self, vault, ch))
        continue;

      if ((GET_OBJ_WEIGHT(obj) + vault->weight) > vault->size)
      {
        ch->send(QStringLiteral("%1 won't fit in the vault!\n").arg(GET_OBJ_SHORT(obj)));
        continue;
      }

      QString buffer;
      if (!ch->isImmortalPlayer())
        buffer = QStringLiteral("%1 added %2 to %3's vault.").arg(GET_NAME(ch)).arg(GET_OBJ_SHORT(obj)).arg(owner);
      else
        buffer = QStringLiteral("%1 added %2[%3] to %4's vault.").arg(GET_NAME(ch)).arg(GET_OBJ_SHORT(obj)).arg(GET_OBJ_VNUM(obj)).arg(owner);

      logvault(buffer, owner);

      ch->send(QStringLiteral("%1 has been placed in the vault.\n").arg(GET_OBJ_SHORT(obj)));
      if (!fullSave(obj) && GET_OBJ_VNUM(obj) > 0)
      {
        item_add(GET_OBJ_VNUM(obj), vault);
        extract_obj(obj);
      }
      else
      {
        obj_from_char(obj);
        item_add(obj, vault);
      }
    }
  }
  else
  {
    if (!(obj = get_obj_in_list_vis(ch, object, ch->carrying)))
    {
      ch->sendln("You don't have anything like that.");
      return;
    }

    if (!can_put_in_vault(obj, self, vault, ch))
      return;

    if ((GET_OBJ_WEIGHT(obj) + vault->weight) > vault->size)
    {
      ch->send(QStringLiteral("%1 won't fit in the vault!\n").arg(GET_OBJ_SHORT(obj)));
      return;
    }

    QString buffer;
    if (!ch->isImmortalPlayer())
      buffer = QStringLiteral("%1 added %2 to %3's vault.").arg(GET_NAME(ch)).arg(GET_OBJ_SHORT(obj)).arg(owner);
    else
      buffer = QStringLiteral("%1 added %2[%3] to %4's vault.").arg(GET_NAME(ch)).arg(GET_OBJ_SHORT(obj)).arg(GET_OBJ_VNUM(obj)).arg(owner);

    logvault(buffer, owner);

    ch->send(QStringLiteral("%1 has been placed in the vault.\n").arg(GET_OBJ_SHORT(obj)));

    if (!fullSave(obj) && GET_OBJ_VNUM(obj) > 0)
    {
      item_add(GET_OBJ_VNUM(obj), vault);
      extract_obj(obj);
    }
    else
    {
      obj_from_char(obj);
      item_add(obj, vault);
    }
  }
  save_vault(owner);
  ch->save_char_obj();
}

void sort_vault(const vault_data &vault, sorted_vault &sv)
{
  ObjectPtr obj;

  for (vault_items_data *items = vault.items; items; items = items->next)
  {
    obj = items->obj;
    if (obj == nullptr)
    {
      obj = get_obj(items->item_vnum);
    }

    if (GET_OBJ_SHORT(obj) != nullptr)
    {
      auto &o = sv.vault_content_qty[GET_OBJ_SHORT(obj)];
      o.first = obj;
      if (o.second == 0)
      {
        // sv.vault_contents.push_back(GET_OBJ_SHORT(obj));
        sv.vault_contents.insert(sv.vault_contents.begin(), GET_OBJ_SHORT(obj));
      }
      o.second += items->count;
      sv.weight += (obj->obj_flags.weight * items->count);
    }
  }
}

void Character::vault_list(QString owner, bool details)
{
  vault_items_data *items;
  vault_data *vault;
  ObjectPtr obj;
  int objects = 0, self = 0;
  int diff_len = 0;
  int sectionbuf_len = 0;
  int linebuf_len = 0;

  if (!owner.isEmpty())
  {
    owner = owner.toLower();
    owner[0] = owner[0].toUpper();
  }

  if (owner == GET_NAME(this))
    self = 1;

  if (!(vault = has_vault(owner)))
  {
    if (self)
      send("You don't have a vault.\n");
    else
      send(QStringLiteral("%1 doesn't have a vault.\n").arg(owner));
    return;
  }

  if (!getDC()->has_vault_access(GET_NAME(this), vault))
  {
    send(QStringLiteral("You don't have access to %1's vault.\n").arg(owner));
    return;
  }

  sorted_vault sv;
  sort_vault(*vault, sv);

  if (sv.weight != vault->weight)
  {
    if (self)
    {
      send(QStringLiteral("Some objects in your vault have changed weight.\nYour vault's weight has been recalculated from %1 to %2.\n").arg(vault->weight).arg(sv.weight));
    }
    vault->weight = sv.weight;
  }

  if (sv.vault_contents.empty())
  {
    if (self)
    {
      send(QStringLiteral("Your vault is currently empty and can hold %1 pounds.\n").arg(vault->size));
    }
    else
    {
      send(QStringLiteral("%1's vault is currently empty.\n").arg(owner));
    }
    return;
  }

  if (self)
  {
    send(QStringLiteral("Your vault is at %1 of %2 maximum pounds and contains:\n").arg(vault->weight).arg(vault->size));
  }
  else
  {
    send(QStringLiteral("%1's vault is at %2 of %3 maximum pounds and contains:\n").arg(owner).arg(vault->weight).arg(vault->size));
  }

  const auto has_condition = [](ObjectPtr obj)
  {
    return obj->obj_flags.type_flag == ITEM_ARMOR ||
           obj->obj_flags.type_flag == ITEM_WEAPON ||
           obj->obj_flags.type_flag == ITEM_FIREWEAPON ||
           obj->obj_flags.type_flag == ITEM_CONTAINER ||
           obj->obj_flags.type_flag == ITEM_INSTRUMENT ||
           obj->obj_flags.type_flag == ITEM_STAFF ||
           obj->obj_flags.type_flag == ITEM_WAND ||
           obj->obj_flags.type_flag == ITEM_LIGHT;
  };
  const auto entry_name = [&has_condition](ObjectPtr obj, int count)
  {
    QString name;
    if (count > 1)
      name = QStringLiteral("[$5%1$R] ").arg(count);
    name += QStringLiteral("%1$R").arg(GET_OBJ_SHORT(obj));
    if (has_condition(obj))
      name += item_condition(obj);
    return name;
  };

  const auto wear_slots = [](ObjectPtr obj)
  {
    return QFlagsToStrings(obj->obj_flags.wear_flags & ~ObjectPositions(TAKE));
  };

  const auto show_vnum = [this](ObjectPtr obj)
  {
    return getLevel() > IMMORTAL && DC::getInstance()->obj_index.contains(obj->vnum_);
  };

  qsizetype widest_name = 0, widest_level = 0, widest_weight = 0, widest_wear = 0, widest_vnum = 0;
  if (details)
    for (const auto &o_short_description : sv.vault_contents)
    {
      const auto &o = sv.vault_content_qty[o_short_description];
      widest_name = qMax(widest_name, static_cast<qsizetype>(nocolor_strlen(entry_name(o.first, o.second))));
      if (has_condition(o.first))
        widest_level = qMax(widest_level, QString::number(o.first->obj_flags.eq_level).size());
      widest_weight = qMax(widest_weight, QString::number(o.first->obj_flags.weight).size());
      widest_wear = qMax(widest_wear, wear_slots(o.first).size());
      if (show_vnum(o.first))
        widest_vnum = qMax(widest_vnum, QString::number(o.first->vnum_).size());
    }

  // We are showing the last item in vault first because items were inserted at the
  // front of the sv.vault_contents container
  for (const auto &o_short_description : sv.vault_contents)
  {
    const auto &o = sv.vault_content_qty[o_short_description];
    const auto &obj = o.first;
    const auto &count = o.second;
    const auto name = entry_name(obj, count);

    send(name);

    if (details)
    {
      send(QString(widest_name - nocolor_strlen(name), ' '));
      if (has_condition(obj))
        send(QStringLiteral(" $3Lvl: %1$R").arg(obj->obj_flags.eq_level, widest_level));
      else if (widest_level)
        send(QString(widest_level + 6, ' '));
      send(QStringLiteral(" $3Wt: %1$R").arg(obj->obj_flags.weight, widest_weight));

      const auto wear = wear_slots(obj);
      if (show_vnum(obj) && widest_wear)
        send(QStringLiteral(" $3%1$R").arg(wear, -widest_wear));
      else if (!wear.isEmpty())
        send(QStringLiteral(" $3%1$R").arg(wear));
    }
    else if (has_condition(obj))
    {
      send(QStringLiteral(" $3Lvl: %1$R").arg(obj->obj_flags.eq_level));
    }

    if (show_vnum(obj))
    {
      send(QStringLiteral(" %1").arg(QStringLiteral("[%1]").arg(obj->vnum_), widest_vnum + 2));
    }
    send("\n");
  }
}

void add_new_vault(const char *name, int indexonly)
{
  FILEPtr vfl, tvfl, pvfl;
  vault_data *vault;
  char filename[256], line[MAX_INPUT_LENGTH], buf[MAX_INPUT_LENGTH];
  if (!(vfl = dc_fopen(VAULT_INDEX_FILE, "r")))
  {
    logentry(QStringLiteral("add_new_vault: error opening index file."), IMMORTAL, DC::LogChannel::LOG_BUG);
  }

  if (!(tvfl = dc_fopen(VAULT_INDEX_FILE_TMP, "w")))
  {
    logentry(QStringLiteral("add_new_vault: error opening temp index file."), IMMORTAL, DC::LogChannel::LOG_BUG);
    return;
  }

  if (vfl)
  {
    // read and print each line until we get to $
    dc_fscanf(vfl, "%s\n", line);
    while (*line != '$')
    {
      dc_fprintf(tvfl, "%s\n", line);
      dc_fscanf(vfl, "%s\n", line);
    }
  }
  // we found $, now add in the new name, then the $
  dc_fprintf(tvfl, "%s\n", name);
  dc_fprintf(tvfl, "$\n");
  rename(qPrintable(VAULT_INDEX_FILE_TMP), qPrintable(VAULT_INDEX_FILE));

  if (indexonly)
    return;

  // now create a new vault for the player

  CharacterPtr ch = find_owner(name);

  sprintf(filename, "../vaults/%c/%s.vault", UPPER(*name), name);
  if (!(pvfl = dc_fopen(filename, "w")))
  {
    logentry(QStringLiteral("add_new_vault: error opening new vault file [%1].").arg(filename), IMMORTAL, DC::LogChannel::LOG_BUG);
    return;
  }

  if (ch)
    dc_fprintf(pvfl, "S %llu\n", VAULT_BASE_SIZE * MAX(ch->getLevel(), 1));
  else
    dc_fprintf(pvfl, "S %d\n", VAULT_BASE_SIZE);
  dc_fprintf(pvfl, "$\n");

  sprintf(buf, "%s bought a vault.", name);
  logvault(buf, name);

  // files all done, now add it in game
  total_vaults++;
  RECREATE(vault_table, vault_data, total_vaults);
  CREATE(vault, vault_data, 1);

  vault->owner = str_dup(name);
  if (ch)
    vault->size = VAULT_BASE_SIZE * MAX(ch->getLevel(), 1);
  else
    vault->size = VAULT_BASE_SIZE;
  vault->weight = 0;
  vault->access = {};
  vault->items = {};
  vault->next = vault_table;
  vault_table = vault;

  save_vault(name);
}

CharacterPtr find_owner(QString name)
{
  const auto &character_list = DC::getInstance()->character_list;
  const auto &result = find_if(character_list.begin(), character_list.end(), [&name](const auto &ch)
                               {
                                    if (ch->getNameC() == nullptr)
                                    {
                                      produce_coredump(); //Trying to track down bug that causes mob->name to be nullptr
                                    }
                                    else if (name == GET_NAME(ch) && ch->isPlayer())
                                    {
                                      return true;
                                    }
                                    return false; });

  if (result != end(character_list))
  {
    return *result;
  }

  return {};
}

void vault_log(CharacterPtr ch, QString owner)
{
  if (owner.isEmpty())
    return;
  owner = owner.toLower();
  owner[0] = owner[0].toUpper();

  QString buffer;
  if (owner == clanVName(ch->clan))
  {
    buffer = u"The following are your clan's most recent vault log entries (Times are UTC):\n"_s;
  }
  else
    buffer = u"The following are your most recent vault log entries (Times are UTC):\n"_s;

  QFile vlogfile(u"../vaults/%1/%2.vault.log"_s.arg(owner.at(0)).arg(owner));
  if (!vlogfile.open(QIODevice::ReadOnly | QIODevice::Text))
    return;
  buffer += vlogfile.readAll();

  page_string(ch->desc, const_cast<char *>(qPrintable(buffer)), 1);
}

void logvault(QString message, QString name)
{
  if (name.isEmpty())
  {
    qWarning("Attempt to log message [%s] to an empty vault name.", qPrintable(message));
    return;
  }

  tm *tm = {};
  time_t ct;
  FILEPtr ofile, nfile;
  char buf[MAX_INPUT_LENGTH], line[MAX_INPUT_LENGTH];
  char fname[256], nfname[256];
  int lines = 1;
  char mins[5], hours[5];

  static const char *months[] = {
      "Jan",
      "Feb",
      "Mar",
      "Apr",
      "May",
      "Jun",
      "Jul",
      "Aug",
      "Sep",
      "Oct",
      "Nov",
      "Dec",
  };

  logentry(message, IMMORTAL, DC::LogChannel::LOG_VAULT);

  sprintf(fname, "../vaults/%c/%s.vault.log", name[0].toLatin1(), qPrintable(name));
  sprintf(nfname, "../vaults/%c/%s.vault.log.tmp", name[0].toLatin1(), qPrintable(name));

  if (!(ofile = dc_fopen(fname, "r")))
  {
    if (!(ofile = dc_fopen(fname, "w")))
    {
      sprintf(buf, "vault_log: could not open vault log file [%s].", fname);
      logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
      return;
    }
    dc_fprintf(ofile, "$\n");

    if (!(ofile = dc_fopen(fname, "r")))
    {
      sprintf(buf, "vault_log: could not open vault log file [%s].", fname);
      logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
      return;
    }
  }

  if (!(nfile = dc_fopen(nfname, "w")))
  {
    sprintf(buf, "vault_log: could not open vault log file [%s].", nfname);
    logentry(buf, IMMORTAL, DC::LogChannel::LOG_BUG);
    return;
  }

  ct = time(0);
  tm = localtime(&ct);

  if (tm->tm_min < 10)
    sprintf(mins, "0%d", tm->tm_min);
  else
    sprintf(mins, "%d", tm->tm_min);

  if (tm->tm_hour < 10)
    sprintf(hours, "0%d", tm->tm_hour);
  else
    sprintf(hours, "%d", tm->tm_hour);

  sprintf(buf, "%s %d %s:%s", months[tm->tm_mon], tm->tm_mday, hours, mins);
  dc_fprintf(nfile, "%s :: %s\n", buf, message.toStdString().c_str());

  get_line(ofile, line);
  while (*line != '$' && lines++ < 500)
  {
    dc_fprintf(nfile, "%s\n", line);
    get_line(ofile, line);
  }
  dc_fprintf(nfile, "$\n");

  unlink(fname);
  rename(nfname, fname);
  // sprintf(cmd, "mv -f %s %s", nfname, fname);
  // system(cmd);
}

int sleazy_vault_guy(CharacterPtr ch, ObjectPtr obj, cmd_t cmd, const char *arg,
                     CharacterPtr owner)
{
  if (cmd != cmd_t::LIST && cmd != cmd_t::BUY)
    return ReturnValue::eFAILURE;
  if (ch->isNonPlayer())
    return ReturnValue::eFAILURE;
  char arg1[MAX_INPUT_LENGTH], buf[MAX_STRING_LENGTH];
  arg = one_argument(arg, arg1);

  vault_data *vault = has_vault(GET_NAME(ch));
  vault_data *cvault = ch->clan ? has_vault(clanVName(ch->clan).toStdString().c_str()) : 0;
  if (cmd == cmd_t::LIST)
  {
    if (!vault)
    {
      ch->sendln("You need to level up some before obtaining a vault.");
      return ReturnValue::eSUCCESS;
    }
    else if (vault->size < VAULT_MAX_SIZE)
      sprintf(buf, "$B1)$R Increase the size of vault by 10 lbs: %d platinum.\n", VAULT_UPGRADE_COST);
    else
      sprintf(buf, "1) You cannot increase your vault-size further.\n");
    ch->sendln("$B$2Paul the sleazy vault salesman tells you, 'How aboot a bigger vault? Size matters, you know'$R");

    ch->send(buf);

    sprintf(buf, "$B2)$R Purchase a clan vault: %s\n",
            ch->clan ? cvault ? "Your clan already has a vault" : has_right(ch, CLAN_RIGHTS_VAULT) ? "1000 platinum coins."
                                                                                                   : "You are not authorized to make this purchase."
                     : "You are not a member of any clan.");
    ch->send(buf);

    if (!cvault)
      sprintf(buf, "$B3)$R Increase the size of your clan vault by 10 lbs: %s\n", ch->clan ? "Your clan has no vault." : "You're not in a clan.");
    else if (cvault->size < VAULT_MAX_SIZE)
      sprintf(buf, "$B3)$R Increase the size of your clan vault by 10 lbs: %s\n", has_right(ch, CLAN_RIGHTS_VAULT) ? "200 platinum coins." : "You are not authorized to make this purchase.");
    else
      sprintf(buf, "$B3)$R Increase the size of your clan vault by 10 lbs: You cannot increase the vault's size further.\n");
    ch->send(buf);
    return ReturnValue::eSUCCESS;
  }
  else
  {
    int i = atoi(arg1);
    switch (i)
    {
    case 1:
      if (!vault)
      {
        ch->sendln("You need to level up some before obtaining a vault.");
        return ReturnValue::eSUCCESS;
      }
      if (vault->size >= VAULT_MAX_SIZE)
      {
        ch->sendln("Your vault's size is already at its maximum capacity.");
        return ReturnValue::eSUCCESS;
      }
      if (GET_PLATINUM(ch) < VAULT_UPGRADE_COST)
      {
        ch->sendln("You do not have enough platinum.");
        return ReturnValue::eSUCCESS;
      }
      GET_PLATINUM(ch) -= VAULT_UPGRADE_COST;
      vault->size += 10;
      ch->save_char_obj();
      save_vault(vault->owner);
      ch->sendln("$B$2Paul the sleazy vault salesman tells you, '10 lbs added to your vault.$R'");
      return ReturnValue::eSUCCESS;
    case 2:
      if (cvault)
      {
        ch->sendln("Your clan already has a vault.");
        return ReturnValue::eSUCCESS;
      }
      if (!ch->clan)
      {
        ch->sendln("You're not a member of any clan.");
        return ReturnValue::eSUCCESS;
      }
      if (!has_right(ch, CLAN_RIGHTS_VAULT))
      {
        ch->sendln("You are not authorized to make that purchase.");
        return ReturnValue::eSUCCESS;
      }
      if (GET_PLATINUM(ch) < 1000)
      {
        ch->sendln("You do not have enough platinum.");
        return ReturnValue::eSUCCESS;
      }
      GET_PLATINUM(ch) -= 1000;
      add_new_vault(clanVName(ch->clan).toStdString().c_str(), 0);
      ch->save_char_obj();
      cvault = has_vault(clanVName(ch->clan));
      cvault->size = 500;
      save_vault(clanVName(ch->clan));
      ch->sendln("You have purchased a vault for your clan's perusal.");
      return ReturnValue::eSUCCESS;
    case 3:
      if (!cvault)
      {
        ch->sendln("Your clan does not have a vault.");
        return ReturnValue::eSUCCESS;
      }
      if (!has_right(ch, CLAN_RIGHTS_VAULT))
      {
        ch->sendln("You are not authorized to make that purchase.");
        return ReturnValue::eSUCCESS;
      }
      if (cvault->size >= VAULT_MAX_SIZE)
      {
        ch->sendln("The vault is already at its maximum capacity.");
        return ReturnValue::eSUCCESS;
      }
      if (GET_PLATINUM(ch) < 200)
      {
        ch->sendln("You do not have enough platinum.");
        return ReturnValue::eSUCCESS;
      }
      GET_PLATINUM(ch) -= 200;
      cvault->size += 10;
      ch->save_char_obj();
      save_vault(clanVName(ch->clan));
      ch->sendln("You have added 10 lbs capacity to your clan's vault.");
      return ReturnValue::eSUCCESS;
    }
  }
  return ReturnValue::eFAILURE;
}

void vault_search_usage(CharacterPtr ch)
{
  ch->sendln("Usage: vault search [ keyword <keyword> ] | [ level <levels> ] | [ class <class> ] | ...");
  ch->sendln("keyword <keyword>  -  Single word keyword. Can be used multiple times.");
  ch->sendln("level <levels>     -  Single object level or range of levels.");
  ch->sendln("class <class>      -  Objects usable by that class, including any-class objects.\n");
  ch->sendln("Examples:");
  ch->sendln("vault search keyword staff");
  ch->sendln("vault search level 55");
  ch->sendln("vault search keyword staff level 55.");
  ch->sendln("vault search keyword staff level 40-60.");
  ch->sendln("vault search class warrior level 40-60.\n");
}

int vault_search(CharacterPtr ch, const char *args)
{
  int objects = 0;
  bool owner_shown = false;
  int vaults_searched = 0;
  int objects_found = 0;
  QString arg1{};
  QString arguments{args};
  std::list<vault_search_parameter>::iterator p;
  bool nomatch;

  std::tie(arg1, arguments) = half_chop(arguments);

  if (arg1.isEmpty())
  {
    vault_search_usage(ch);
    return ReturnValue::eFAILURE;
  }

  std::list<vault_search_parameter> search;
  vault_search_parameter parameter;

  // parse our arguments and setup a list of the things we want to search for
  do
  {
    if (arg1 == "keyword")
    {
      std::tie(arg1, arguments) = half_chop(arguments);
      if (arg1.isEmpty())
      {
        ch->sendln("Missing keyword parameter.\n");
        vault_search_usage(ch);
        return ReturnValue::eFAILURE;
      }
      else
      {
        parameter.type = vault_search_type::KEYWORD;
        parameter.str_argument = arg1;
        search.push_back(parameter);
        // We need
        parameter.type = vault_search_type::UNDEFINED;
      }
    }
    else if (arg1 == "level")
    {
      std::tie(arg1, arguments) = half_chop(arguments);
      if (arg1.isEmpty())
      {
        ch->sendln("Missing level parameter.\n");
        vault_search_usage(ch);
        return ReturnValue::eFAILURE;
      }
      else
      {
        // start parsing level and level ranges
        size_t pos;
        QString level_string(arg1);

        // if a '-' is not found then assume a single number is specified
        if ((pos = level_string.indexOf('-')) == -1)
        {
          bool ok = false;
          parameter.int_argument = arg1.toInt(&ok);
          // Check if a non numeric value is passed
          if (!ok)
          {
            ch->sendln("Invalid level specified.\n");
            vault_search_usage(ch);
            return ReturnValue::eFAILURE;
          }

          parameter.type = vault_search_type::LEVEL;
          search.push_back(parameter);
        }
        else
        {
          // Get the first half of a level range
          QString min_level_string = level_string.sliced(0, pos);
          bool ok = false;
          parameter.int_argument = min_level_string.toInt(&ok);
          // Check if a non numeric value is passed
          if (!ok)
          {
            ch->sendln("Invalid minimum level specified.\n");
            vault_search_usage(ch);
            return ReturnValue::eFAILURE;
          }

          parameter.type = vault_search_type::MIN_LEVEL;
          search.push_back(parameter);

          // Get the second half of a level range
          QString max_level_string = level_string.sliced(pos + 1);
          ok = false;
          parameter.int_argument = max_level_string.toInt(&ok);
          // Check if a non numeric value is passed
          if (!ok)
          {
            ch->sendln("Invalid maximum level specified.\n");
            vault_search_usage(ch);
            return ReturnValue::eFAILURE;
          }

          parameter.type = vault_search_type::MAX_LEVEL;
          search.push_back(parameter);
        } // end of level range parsing
      } // end of level parsing
    }
    else if (arg1 == "class")
    {
      static const QList<QPair<QString, int>> classes = {
          {u"warrior"_s, ITEM_WARRIOR}, {u"mage"_s, ITEM_MAGE}, {u"thief"_s, ITEM_THIEF}, {u"cleric"_s, ITEM_CLERIC}, {u"paladin"_s, ITEM_PAL}, {u"anti-paladin"_s, ITEM_ANTI}, {u"barbarian"_s, ITEM_BARB}, {u"monk"_s, ITEM_MONK}, {u"ranger"_s, ITEM_RANGER}, {u"druid"_s, ITEM_DRUID}, {u"bard"_s, ITEM_BARD}};

      std::tie(arg1, arguments) = half_chop(arguments);
      const auto found = std::ranges::find_if(classes, [&arg1](const auto &c)
                                              { return !arg1.isEmpty() && c.first.startsWith(arg1, Qt::CaseInsensitive); });
      if (found == classes.end())
      {
        ch->sendln("Invalid class specified.\n");
        vault_search_usage(ch);
        return ReturnValue::eFAILURE;
      }

      parameter.type = vault_search_type::CLASS;
      parameter.int_argument = found->second;
      search.push_back(parameter);
    }
    else
    {
      ch->sendln("Invalid argument.\n");
      vault_search_usage(ch);
      return ReturnValue::eFAILURE;
    }
    std::tie(arg1, arguments) = half_chop(arguments);
  } while (!arg1.isEmpty());

  // now that we know what we're looking for, let's search through all the vaults to find it
  for (vault_data *vault = vault_table; vault; vault = vault->next)
  {
    if (vault && !vault->owner.isEmpty() && ch->getDC()->has_vault_access(ch, vault))
    {
      vaults_searched++;
      objects = 0;
      owner_shown = false;

      sorted_vault sv;
      sort_vault(*vault, sv);

      for (const auto &o_short_description : sv.vault_contents)
      {
        const auto &o = sv.vault_content_qty[o_short_description];
        const auto &obj = o.first;

        nomatch = false;
        // look through each search parameter to see if any of them don't match the current object
        for (p = search.begin(); p != search.end(); ++p)
        {
          switch ((*p).type)
          {
          case vault_search_type::UNDEFINED:
            break;
          case vault_search_type::KEYWORD:
            if (!isexact((*p).str_argument, obj->Name()))
            {
              nomatch = true;
            }
            break;
          case vault_search_type::LEVEL:
            if (obj->obj_flags.eq_level != (*p).int_argument)
            {
              nomatch = true;
            }
            break;
          case vault_search_type::MIN_LEVEL:
            if (obj->obj_flags.eq_level < (*p).int_argument)
            {
              nomatch = true;
            }
            break;
          case vault_search_type::MAX_LEVEL:
            if (obj->obj_flags.eq_level > (*p).int_argument)
            {
              nomatch = true;
            }
            break;
          case vault_search_type::CLASS:
            if (!(obj->obj_flags.extra_flags & ((*p).int_argument | ITEM_ANY_CLASS)))
            {
              nomatch = true;
            }
            break;
          }

          // if something didn't match break out of the parameter search so we can move on to another object
          if (nomatch)
          {
            break;
          }
        } // end of parameter for loop

        // something did't match so move on to another object
        if (nomatch)
        {
          continue;
        }

        if (!owner_shown)
        {
          owner_shown = true;
          ch->send(QStringLiteral("\n%1:\n").arg(vault->owner));
        }

        const auto &count = o.second;
        objects_found += count;
        if (count > 1)
        {
          ch->send(u"[$5%1$R] "_s.arg(count));
        }

        ch->send(u"%1$R"_s.arg(GET_OBJ_SHORT(obj)));

        if (obj->obj_flags.type_flag == ITEM_ARMOR ||
            obj->obj_flags.type_flag == ITEM_WEAPON ||
            obj->obj_flags.type_flag == ITEM_FIREWEAPON ||
            obj->obj_flags.type_flag == ITEM_CONTAINER ||
            obj->obj_flags.type_flag == ITEM_INSTRUMENT ||
            obj->obj_flags.type_flag == ITEM_STAFF ||
            obj->obj_flags.type_flag == ITEM_WAND ||
            obj->obj_flags.type_flag == ITEM_LIGHT)
        {
          ch->send(u"%1 $3Lvl: %2$R"_s.arg(item_condition(obj)).arg(obj->obj_flags.eq_level));
        }

        if (ch->getLevel() > IMMORTAL && DC::getInstance()->obj_index.contains(obj->vnum_))
        {
          ch->send(u" [%1]"_s.arg(obj->vnum_));
        }
        ch->sendln();
      } // for loop of objects
    } // if we have access to vault
  } // for loop of vaults

  ch->send(QStringLiteral("\nSearched %1 vaults and found %2 objects.\n").arg(vaults_searched).arg(objects_found));

  return ReturnValue::eSUCCESS;
}
