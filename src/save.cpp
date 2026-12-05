/***************************************************************************
 *  file: save.c, Database module.                        Part of DIKUMUD  *
 *  Usage: Saving and loading of characters                                *
 *  Copyright (C) 1990, 1991 - see 'license.doc' for complete information. *
 *                                                                         *
 *  Copyright (C) 1992, 1993 Michael Chastain, Michael Quan, Mitchell Tse  *
 *  Rewritten by MERC Industries, based on crash.c by prometheus           *
 *  (Taquin Ho) and abaddon (Jeff Stile).                                  *
 *  You can use our stuff in any way you like whatsoever so long as ths   *
 *  copyright notice remains intact.  If you like it please drop a line    *
 *  to mec\@garnet.berkeley.edu.                                            *
 *                                                                         *
 *  This is free software and you are benefitting.  We hope that you       *
 *  share your changes too.  What goes around, comes around.               *
 ***************************************************************************/
/* $Id: save.cpp,v 1.76 2015/06/15 01:06:10 pirahna Exp $ */

#include <qcompare.h>
#include <qsharedpointer.h>
#include <assert.h>
#include <qchar.h>
#include <qdebug.h>
#include <qiterator.h>
#include <qlist.h>
#include <qlogging.h>
#include <qmap.h>
#include <qregularexpression.h>
#include <qstring.h>
#include <qswap.h>
#include <qtypes.h>
#include <stdio.h>
#include <time.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>

#include "DC/dcstdio.h"
#include "DC/DC.h"
#include "DC/room.h"
#include "DC/character.h"
#include "DC/spells.h"
#include "DC/player.h"
#include "DC/db.h"
#include "DC/connect.h"
#include "DC/handler.h"
#include "DC/vault.h"
#include "DC/memory.h"
#include "DC/Index.h"
#include "DC/Trace.h"
#include "DC/affect.h"
#include "DC/class.h"
#include "DC/common.h"
#include "DC/isr.h"
#include "DC/levels.h"
#include "DC/obj.h"
#include "DC/quest.h"
#include "DC/structs.h"
#include "DC/timeinfo.h"

#ifdef USE_SQL
#include <libpq-fe.h>
#include <iostream>

#include "Backend/Database.h"

extern Database db;
#endif

ObjectPtr obj_store_to_char(CharacterPtr ch, FILEPtr fpsave, ObjectPtr last_cont);
bool put_obj_in_store(ObjectPtr obj, CharacterPtr ch, FILEPtr fpsave, int wear_pos);
void restore_weight(ObjectPtr obj);
QString fread_alias_string(FILEPtr fpsave);

// return 1 on success
// return 0 on failure
// donno where it would fail off hand though unless we ran out of HD space
// or had a failure.  I'm just not willing to code that much fault protection in
// -pir
void Player::save_char_aliases(FILEPtr fpsave)
{
  uint32_t tmp_size = aliases_.size();
  dc_fwrite(&tmp_size, sizeof(tmp_size), 1, fpsave);

  // write the aliases out
  for (const auto [alias, command] : aliases_.asKeyValueRange())
  {
    // note that we save the number of characters in tmp_size
    tmp_size = alias.length();
    dc_fwrite(&tmp_size, sizeof(tmp_size), 1, fpsave);
    // but we actually write tmp_size +1 to get the trailing \0
    dc_fwrite(alias.toStdString().c_str(), sizeof(char), (tmp_size + 1), fpsave);

    tmp_size = command.length();
    dc_fwrite(&tmp_size, sizeof(tmp_size), 1, fpsave);
    dc_fwrite(command.toStdString().c_str(), sizeof(char), (tmp_size + 1), fpsave);
  }
}

// return pointer to aliases or nullptr
aliases_t read_char_aliases(FILEPtr fpsave)
{
  uint32_t total{};
  dc_fread(&total, sizeof(total), 1, fpsave);

  aliases_t aliases;
  for (auto x = 0; x < total; x++)
  {
    QString keyword = fread_alias_string(fpsave);
    QString command = fread_alias_string(fpsave);
    if (keyword.isEmpty() || command.isEmpty())
    {
      logentry(QStringLiteral("Removing command alias [%1] because it's missing a keyword.").arg(command));
      continue;
    }

    aliases[keyword] = command;
  }

  return aliases;
}

QString fread_alias_string(FILEPtr fpsave)
{
  uint32_t tmp_size{};
  size_t read_count = dc_fread(&tmp_size, sizeof(tmp_size), 1, fpsave);
  if (read_count != 1)
  {
    logentry(QStringLiteral("fread_alias_string: dc_fread() read %1 bytes instead of %2 at position %3").arg(read_count).arg(sizeof(tmp_size)).arg(dc_ftell(fpsave)));
    return QString();
  }

  if (!tmp_size)
  {
    dc_fseek(fpsave, 1, SEEK_CUR);
    // qDebug() << "fread_alias_string: tmp_size=" << tmp_size << " forwarding FILEPtr 1 byte.";
    return QString();
  }
  else
  {
    std::unique_ptr<char[]> buffer(new char[tmp_size + 1]);
    assert(buffer);
    dc_fread(buffer.get(), sizeof(char), (tmp_size + 1), fpsave);
    return QString(buffer.get());
  }
  return QString();
}

void fwrite_var_string(const char *str, FILEPtr fpsave)
{
  uint16_t tmp_size{};

  if (str)
  {
    tmp_size = strlen(str) + 1; // count the null terminator
  }

  dc_fwrite(&tmp_size, sizeof(tmp_size), 1, fpsave);

  if (str)
  {
    dc_fwrite(str, sizeof(char), (tmp_size), fpsave);
  }
}

void fwrite_var_string(QString str, FILEPtr fpsave)
{
  fwrite_var_string(qPrintable(str), fpsave);
}

char *fread_var_string(FILEPtr fpsave)
{
  uint16_t tmp_size = 0;
  char *tmp_str = {};

  size_t records_read = dc_fread(&tmp_size, sizeof(tmp_size), 1, fpsave);
  if (tmp_size > 0 && records_read > 0)
  {
    tmp_str = (char *)dc_alloc(tmp_size, sizeof(char));
    assert(tmp_str);
    if (tmp_str == nullptr)
    {
      return {};
    }

    records_read = dc_fread(tmp_str, sizeof(char), tmp_size, fpsave);
    if (records_read > 0)
    {
      return tmp_str;
    }
    dc_free(tmp_str);
  }

  return {};
}

QString fread_var_qstring(FILEPtr fpsave)
{
  QFile file;
  uint16_t tmp_size = 0;
  if (auto success = file.open(fpsave.get(), QIODevice::ReadOnly, QFileDevice::DontCloseHandle); success)
  {
    auto count = file.read((char *)&tmp_size, sizeof(tmp_size));
    auto buffer = file.read(tmp_size);
    // qWarning("count was %lld, value read was %u, next read returned [%s] (%lld)", count, tmp_size, qPrintable(buffer), buffer.length());
    return buffer;
  }

  return {};
}

void Mobile::save(FILEPtr fpsave)
{
  dc_fwrite(&(vnum_), sizeof(int32_t), 1, fpsave);
  dc_fwrite(&(default_pos), sizeof(default_pos), 1, fpsave);
  dc_fwrite(&(attack_type), sizeof(attack_type), 1, fpsave);
  dc_fwrite(&(actflags), sizeof(actflags), 1, fpsave);
  dc_fwrite(&(damnodice), sizeof(damnodice), 1, fpsave);
  dc_fwrite(&(damsizedice), sizeof(damsizedice), 1, fpsave);

  // Any future additions to this save file will need to be placed LAST here with a 3 letter code
  // and appropriate strcmp statement in the read_mob_data object

  dc_fwrite("STP", sizeof(char), 3, fpsave);
}

void Mobile::read(FILEPtr fpsave)
{
  dc_fread(&(vnum_), sizeof(int32_t), 1, fpsave);
  dc_fread(&(default_pos), sizeof(default_pos), 1, fpsave);
  dc_fread(&(attack_type), sizeof(attack_type), 1, fpsave);
  dc_fread(&(actflags), sizeof(actflags), 1, fpsave);
  dc_fread(&(damnodice), sizeof(damnodice), 1, fpsave);
  dc_fread(&(damsizedice), sizeof(damsizedice), 1, fpsave);

  char typeflag[4] = {};
  dc_fread(&typeflag, sizeof(char), 3, fpsave);

  // Add new items in this format
  //  if(!strcmp(typeflag, "XXX"))
  //    do_something

  // Any future additions to this read file will need to be placed LAST

  // at this point, typeflag should = "STP", and we're done reading mob data
}

// TODO - make sure I go back and update the time_data s everywhere when
// we lose link, or logout, etc so that the 'played' variable is correct

void fwrite_string_tilde(FILEPtr fpsave)
{
  char buf[40];
  strcpy(buf, "Bugfixbugfixbugfixbugfixbugfixbugfix~");
  dc_fwrite(&buf, 37, 1, fpsave);
}
void Player::save(FILEPtr fpsave, time_data tmpage)
{
  char buffer[PASSWORD_LEN + 1] = {};
  strncpy(buffer, qPrintable(pwd), PASSWORD_LEN + 1);
  dc_fwrite(&buffer, sizeof(char), PASSWORD_LEN + 1, fpsave);
  save_char_aliases(fpsave);

  fwrite_string_tilde(fpsave);
  dc_fwrite(&(rdeaths), sizeof(rdeaths), 1, fpsave);
  dc_fwrite(&(pdeaths), sizeof(pdeaths), 1, fpsave);
  dc_fwrite(&(pkills), sizeof(pkills), 1, fpsave);
  dc_fwrite(&(pklvl), sizeof(pklvl), 1, fpsave);
  // we save tmpage cause it was calculated when all eq was off
  dc_fwrite(&(tmpage), sizeof(time_data), 1, fpsave);
  dc_fwrite(&(bad_pw_tries), sizeof(bad_pw_tries), 1, fpsave);
  dc_fwrite(&(practices), sizeof(practices), 1, fpsave);
  dc_fwrite(&(bank), sizeof(bank), 1, fpsave);
  dc_fwrite(&(toggles), sizeof(toggles), 1, fpsave);
  dc_fwrite(&(punish), sizeof(punish), 1, fpsave);
  fwrite_var_string(last_site, fpsave);
  fwrite_var_string(poofin, fpsave);
  fwrite_var_string(poofout, fpsave);
  fwrite_var_string(getPrompt(), fpsave);
  fwrite_var_string("NewSaveType", fpsave);

  // Quest bitvector one
  if (quest_bv1)
  {
    dc_fwrite("QS1", sizeof(char), 3, fpsave);
    dc_fwrite(&(quest_bv1), sizeof(quest_bv1), 1, fpsave);
  }

  // Saving throw mods
  dc_fwrite("SVM", sizeof(char), 3, fpsave);
  dc_fwrite(&(saves_mods), sizeof(saves_mods[0]), SAVE_TYPE_MAX + 1, fpsave); // Write the whole array

  // Specializations
  dc_fwrite("SPC", sizeof(char), 3, fpsave);
  dc_fwrite(&(specializations), sizeof(specializations), 1, fpsave);

  // Stat metas
  if (statmetas)
  {
    dc_fwrite("STM", sizeof(char), 3, fpsave);
    dc_fwrite(&(statmetas), sizeof(statmetas), 1, fpsave);
  }

  // Ki metas
  if (kimetas)
  {
    dc_fwrite("KIM", sizeof(char), 3, fpsave);
    dc_fwrite(&(kimetas), sizeof(kimetas), 1, fpsave);
  }
  // autojoinin'
  if (!joining.empty())
  {
    dc_fwrite("JIN", sizeof(char), 3, fpsave);
    fwrite_var_string(getJoining(), fpsave);
  }

  dc_fwrite("QST", sizeof(char), 3, fpsave);
  dc_fwrite(&(quest_points), sizeof(quest_points), 1, fpsave);
  for (int j = 0; j < QUEST_MAX_CANCEL; j++)
    dc_fwrite(&(quest_cancel[j]), sizeof(quest_cancel[j]), 1, fpsave);
  for (int j = 0; j <= QUEST_TOTAL / ASIZE; j++)
    dc_fwrite(&(quest_complete[j]), sizeof(quest_complete[j]), 1, fpsave);
  if (buildLowVnum)
  {
    dc_fwrite("BLO", sizeof(char), 3, fpsave);
    dc_fwrite(&(buildLowVnum), sizeof(buildLowVnum), 1, fpsave);
  }
  if (buildHighVnum)
  {
    dc_fwrite("BHI", sizeof(char), 3, fpsave);
    dc_fwrite(&(buildHighVnum), sizeof(buildHighVnum), 1, fpsave);
  }
  if (buildMLowVnum)
  {
    dc_fwrite("BMO", sizeof(char), 3, fpsave);
    dc_fwrite(&(buildMLowVnum), sizeof(buildMLowVnum), 1, fpsave);
  }
  if (buildMHighVnum)
  {
    dc_fwrite("BMI", sizeof(char), 3, fpsave);
    dc_fwrite(&(buildMHighVnum), sizeof(buildMHighVnum), 1, fpsave);
  }
  if (buildOLowVnum)
  {
    dc_fwrite("BOO", sizeof(char), 3, fpsave);
    dc_fwrite(&(buildOLowVnum), sizeof(buildOLowVnum), 1, fpsave);
  }
  if (buildOHighVnum)
  {
    dc_fwrite("BOI", sizeof(char), 3, fpsave);
    dc_fwrite(&(buildOHighVnum), sizeof(buildOHighVnum), 1, fpsave);
  }
  if (profession)
  {
    dc_fwrite("PRO", sizeof(char), 3, fpsave);
    dc_fwrite(&(profession), sizeof(profession), 1, fpsave);
  }
  if (wizinvis)
  {
    dc_fwrite("WIZ", sizeof(char), 3, fpsave);
    dc_fwrite(&(wizinvis), sizeof(wizinvis), 1, fpsave);
  }
  if (config != nullptr)
  {
    for (auto setting = config->constBegin(); setting != config->constEnd(); ++setting)
    {
      if (setting.key() == "color.good" ||
          setting.key() == "color.bad" ||
          setting.key() == "tell.history.timestamp" ||
          setting.key() == "gossip.history.timestamp" ||
          setting.key() == "locale" ||
          setting.key() == "mode" ||
          setting.key() == "timezone" ||
          setting.key() == "fighting.showdps" ||
          setting.key() == "sustain" ||
          setting.key() == "dateformat")
      {
        dc_fwrite("OPT", sizeof(char), 3, fpsave);
        fwrite_var_string(setting.key(), fpsave);
        fwrite_var_string(setting.value(), fpsave);
      }
    }
  }
  if (ignoring.empty() == false)
  {
    for (const auto &name : ignoring.asKeyValueRange())
    {
      if (name.second.ignore)
      {
        dc_fwrite("IGN", sizeof(char), 3, fpsave);
        fwrite_var_string(name.first, fpsave);
        dc_fwrite(&name.second.ignored_count, sizeof(name.second.ignored_count), 1, fpsave);
      }
    }
  }

  // Any future additions to this save file will need to be placed LAST here with a 3 letter code
  // and appropriate strcmp statement in the read_mob_data object

  dc_fwrite("STP", sizeof(char), 3, fpsave);
}

qsizetype fread_to_tilde(FILEPtr fpsave, QString filename)
{
  qsizetype characters_read{};
  QString buffer;
  char a{};

  while (characters_read++ < 160)
  {
    if (dc_feof(fpsave))
    {
      qDebug("%s", QStringLiteral("fread_to_tilde: unexpected EOF in %1").arg(filename).toStdString().c_str());
      return characters_read;
    }

    if (dc_ferror(fpsave))
    {
      qDebug("%s", QStringLiteral("fread_to_tilde: unexpected error in %1").arg(filename).toStdString().c_str());
      return characters_read;
    }

    long before_fread_offset = dc_ftell(fpsave);
    size_t read_count = dc_fread(&a, 1, 1, fpsave);
    long after_fread_offset = dc_ftell(fpsave);
    if (read_count != 1)
    {
      qDebug("%s", QStringLiteral("fread_to_tilde: dc_fread returned %1 at position %2 now at position %3 in %4").arg(read_count).arg(before_fread_offset).arg(after_fread_offset).arg(filename).toStdString().c_str());
    }

    buffer += a;
    if (a == '~')
    {
      break;
    }
  }

  if (characters_read >= 160)
  {
    qDebug("%s", QStringLiteral("fread_to_tilde: >= 160 buffer: [%1] in %2").arg(buffer).arg(filename).toStdString().c_str());
  }

  return characters_read;
}

bool Player::read(FILEPtr fpsave, CharacterPtr ch, QString filename)
{
  if (!ch)
  {
    return false;
  }

  char typeflag[4] = {};
  golem = 0;
  quest_points = 0;
  for (int j = 0; j < QUEST_MAX_CANCEL; j++)
    quest_cancel[j] = 0;
  for (int j = 0; j <= QUEST_TOTAL / ASIZE; j++)
    quest_complete[j] = 0;

  char buffer[22] = {};
  dc_fread(&buffer, sizeof(char), PASSWORD_LEN + 1, fpsave);
  pwd = buffer;
  aliases_ = read_char_aliases(fpsave);
  if (ch->has_skill(NEW_SAVE))
  {
    if (fread_to_tilde(fpsave, filename) >= 160)
    {
      logbug(QStringLiteral("read_Player: Error reading %1. fread_to_tilde >= 160. Aborting.").arg(ch->getName()));
      return false;
    }
  }
  dc_fread(&(rdeaths), sizeof(rdeaths), 1, fpsave);
  dc_fread(&(pdeaths), sizeof(pdeaths), 1, fpsave);
  dc_fread(&(pkills), sizeof(pkills), 1, fpsave);
  dc_fread(&(pklvl), sizeof(pklvl), 1, fpsave);
  dc_fread(&(time), sizeof(time_data), 1, fpsave);
  dc_fread(&(bad_pw_tries), sizeof(bad_pw_tries), 1, fpsave);
  dc_fread(&(practices), sizeof(practices), 1, fpsave);
  dc_fread(&(bank), sizeof(bank), 1, fpsave);
  dc_fread(&(toggles), sizeof(toggles), 1, fpsave);
  dc_fread(&(punish), sizeof(punish), 1, fpsave);
  last_site = fread_var_string(fpsave);
  poofin = fread_var_string(fpsave);
  poofout = fread_var_string(fpsave);
  setPrompt(fread_var_string(fpsave));

  QString tmp = fread_var_string(fpsave);
  if (tmp.isEmpty() || tmp != "NewSaveType")
  {
    tmp = fread_var_string(fpsave);
    tmp = fread_var_string(fpsave);
  }
  skillchange = 0;

  dc_fread(&typeflag, sizeof(char), 3, fpsave);

  if (!strcmp("QS1", typeflag))
  {
    dc_fread(&quest_bv1, sizeof(quest_bv1), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }

  if (!strcmp("SVM", typeflag))
  {
    dc_fread(&(saves_mods), sizeof(saves_mods[0]), SAVE_TYPE_MAX + 1, fpsave); // read the whole array
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }

  if (!strcmp("SPC", typeflag))
  {
    dc_fread(&(specializations), sizeof(specializations), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }

  if (!strcmp("STM", typeflag))
  {
    dc_fread(&statmetas, sizeof(statmetas), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }

  if (!strcmp("KIM", typeflag))
  {
    dc_fread(&kimetas, sizeof(kimetas), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  joining = {};

  if (!strcmp("JIN", typeflag))
  {
    QString buffer = fread_var_string(fpsave);
    setJoining(buffer);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  if (!strcmp("QST", typeflag))
  {
    dc_fread(&(quest_points), sizeof(quest_points), 1, fpsave);
    for (int j = 0; j < QUEST_MAX_CANCEL; j++)
      dc_fread(&(quest_cancel[j]), sizeof(quest_cancel[j]), 1, fpsave);
    for (int j = 0; j <= QUEST_TOTAL / ASIZE; j++)
      dc_fread(&(quest_complete[j]), sizeof(quest_complete[j]), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  if (!strcmp("BLO", typeflag))
  {
    dc_fread(&buildLowVnum, sizeof(buildLowVnum), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  if (!strcmp("BHI", typeflag))
  {
    dc_fread(&buildHighVnum, sizeof(buildHighVnum), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  if (!strcmp("BMO", typeflag))
  {
    dc_fread(&buildMLowVnum, sizeof(buildMLowVnum), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  if (!strcmp("BMI", typeflag))
  {
    dc_fread(&buildMHighVnum, sizeof(buildMHighVnum), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  if (!strcmp("BOO", typeflag))
  {
    dc_fread(&buildOLowVnum, sizeof(buildOLowVnum), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  if (!strcmp("BOI", typeflag))
  {
    dc_fread(&buildOHighVnum, sizeof(buildOHighVnum), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  if (!strcmp("PRO", typeflag))
  {
    dc_fread(&profession, sizeof(profession), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  if (!strcmp("WIZ", typeflag))
  {
    dc_fread(&wizinvis, sizeof(wizinvis), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  while (!strcmp("OPT", typeflag))
  {
    if (config == nullptr)
    {
      config = new PlayerConfig();
    }

    QString key = fread_var_string(fpsave);
    QString value = fread_var_string(fpsave);
    if (QRegularExpression("^(color.(good|bad)|(tell|gossip).history.timestamp|locale|mode|fighting.showdps|timezone|sustain)$").match(key).hasMatch())
    {
      config->insert(key, value);
    }

    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  while (!strcmp("IGN", typeflag))
  {
    auto name_to_ignore = QString(fread_var_string(fpsave));
    if (!name_to_ignore.isEmpty())
    {
      ignore_entry ie = {true, 0};
      dc_fread(&ie.ignored_count, sizeof(ie.ignored_count), 1, fpsave);
      ignoring[name_to_ignore.toLower()] = ie;
    }

    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }

  skillchange = 0;
  // Add new items in this format
  //  if(!strcmp(typeflag, "XXX"))
  //    do_something

  // Any future additions to this read file will need to be placed LAST

  // at this point, typeflag should = "STP", and we're done reading mob data
  return true;
}

bool Character::save_pc_or_mob_data(FILEPtr fpsave, time_data tmpage)
{
  if (isNonPlayer())
  {
    mobdata->save(fpsave);
    return true;
  }
  else if (isPlayer())
  {
    player->save(fpsave, tmpage);
    return true;
  }

  logbug(QStringLiteral("save_pc_or_mob_data: %1 not an NPC and not a player.").arg(getName()));
  return false;
}

bool read_pc_or_mob_data(CharacterPtr ch, FILEPtr fpsave, QString filename)
{
  if (ch->isNonPlayer())
  {
    ch->player = {};
    ch->mobdata = MobilePtr::create();
    ch->mobdata->read(fpsave);
  }
  else
  {
    ch->mobdata = {};
    ch->player = new Player;
    ch->setType(Character::Type::Player);
    if (!ch->player->read(fpsave, ch, filename))
    {
      return false;
    }
  }
  return true;
}

// return 1 on success
// return 0 on failure
int store_worn_eq(CharacterPtr ch, FILEPtr fpsave)
{
  int wear_pos = -1;
  int iWear = 0;

  for (iWear = 0; iWear < MAX_WEAR; iWear++)
  {
    wear_pos = iWear;
    if (ch->equipment[iWear])
    {
      if (!obj_to_store(ch->equipment[iWear], ch, fpsave, wear_pos))
        return 0;
    }
  }
  return 1;
}

int Character::char_to_store_variable_data(FILEPtr fpsave)
{
  fwrite_var_string(this->getName(), fpsave);
  fwrite_var_string(this->short_desc, fpsave);
  fwrite_var_string(this->long_desc, fpsave);
  fwrite_var_string(this->description, fpsave);
  fwrite_var_string(this->title, fpsave);

  if (!has_skill(NEW_SAVE)) // New save.
    learn_skill(NEW_SAVE, 1, 100);

  for (const auto &skill : this->skills)
  {
    dc_fwrite("SKL", sizeof(char), 3, fpsave);
    dc_fwrite(&(skill.first), sizeof(skill.first), 1, fpsave);
    dc_fwrite(&(skill.second.learned), sizeof(skill.second.learned), 1, fpsave);
    dc_fwrite(&(skill.second.unused), sizeof(skill.second.unused[0]), 5, fpsave);
  }
  dc_fwrite("END", sizeof(char), 3, fpsave);

  affected_type *af;
  int16_t aff_count = 0; // do not change from int16_t

  for (af = this->affected; af; af = af->next)
    aff_count++;

  if (aff_count)
  {
    dc_fwrite("AFS", sizeof(char), 3, fpsave);
    dc_fwrite(&aff_count, sizeof(aff_count), 1, fpsave);
    for (af = this->affected; af; af = af->next)
    {
      dc_fwrite(&(af->type), sizeof(af->type), 1, fpsave);
      dc_fwrite(&(af->duration), sizeof(af->duration), 1, fpsave);
      dc_fwrite(&(af->modifier), sizeof(af->modifier), 1, fpsave);
      dc_fwrite(&(af->location), sizeof(af->location), 1, fpsave);
      dc_fwrite(&(af->bitvector), sizeof(af->bitvector), 1, fpsave);
    }
  }

  tempvariable *mpv;
  for (mpv = this->tempVariable; mpv; mpv = mpv->next)
  {
    if (!mpv->save)
      continue;
    dc_fwrite("MPV", sizeof(char), 3, fpsave);
    fwrite_var_string(mpv->name, fpsave);
    fwrite_var_string(mpv->data, fpsave);
  }

  dc_fwrite("GLD", sizeof(char), 3, fpsave);
  dc_fwrite(&this->gold_, sizeof(this->gold_), 1, fpsave);

  // Any future additions to this save file will need to be placed LAST here with a 3 letter code
  // and appropriate strcmp statement in the read_mob_data object

  dc_fwrite("STP", sizeof(char), 3, fpsave);

  return 1;
}

void debug_file_info(FILEPtr fpsave)
{
  bool eof_state = feof(fpsave.get());
  auto file_position = ftell(fpsave.get());
  if (!fseek(fpsave.get(), 0L, SEEK_END))
  {
    qWarning("Unable to seek to end of file in read_skill");
  }
  auto file_maxposition = ftell(fpsave.get());
  fseek(fpsave.get(), file_position, SEEK_SET);
  logentry(u"file position=%1, maxfile position=%2, eof=%3"_s.arg(file_position).arg(file_maxposition).arg(eof_state));
}

bool read_skill(CharacterPtr ch, FILEPtr fpsave)
{
  if (!fpsave || !ch)
    return false;

  QFile file;
  auto file_is_open = file.open(fpsave.get(), QIODevice::ReadOnly);
  char_skill_data curr = {};

  if (auto count = dc_fread(&(curr.skillnum), sizeof(curr.skillnum), 1, fpsave); count != 1)
  {
    logentry(QStringLiteral("Unable to read a skill from player file for %1 count of %2 != 1.").arg(GET_NAME(ch)).arg(count), IMMORTAL, DC::LogChannel::LOG_BUG);
    debug_file_info(fpsave);
    return false;
  }

  if (auto count = dc_fread(&(curr.learned), sizeof(curr.learned), 1, fpsave); count != 1)
  {
    logentry(QStringLiteral("Unable to read a skill from player file for %1 count of %2 != 1.").arg(GET_NAME(ch)).arg(count), IMMORTAL, DC::LogChannel::LOG_BUG);
    debug_file_info(fpsave);
    return false;
  }

  if (auto count = dc_fread(&(curr.unused), sizeof(curr.unused[0]), 5, fpsave); count != 5)
  {
    logentry(QStringLiteral("Unable to read a skill from player file for %1 count of %2 != 5.").arg(GET_NAME(ch)).arg(count), IMMORTAL, DC::LogChannel::LOG_BUG);
    debug_file_info(fpsave);
    return false;
  }

  //  The above line takes care of these four.  They are here for future use
  //  dc_fread(&(curr.unused[1]), sizeof(curr.unused[1]), 1, fpsave);
  //  dc_fread(&(curr.unused[2]), sizeof(curr.unused[2]), 1, fpsave);
  //  dc_fread(&(curr.unused[3]), sizeof(curr.unused[3]), 1, fpsave);
  //  dc_fread(&(curr.unused[4]), sizeof(curr.unused[4]), 1, fpsave);
  ch->skills[curr.skillnum] = curr;
  return true;
}

bool Character::store_to_char_variable_data(FILEPtr fpsave)
{
  char typeflag[4]{};

  this->setName(fread_var_string(fpsave));
  this->short_desc = fread_var_string(fpsave);
  this->long_desc = fread_var_string(fpsave);
  this->description = fread_var_string(fpsave);
  this->title = fread_var_string(fpsave);

  typeflag[3] = '\0';
  dc_fread(&typeflag, sizeof(char), 3, fpsave);

  while (strcmp(typeflag, "END"))
  {
    read_skill(this, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }

  dc_fread(&typeflag, sizeof(char), 3, fpsave);

  if (!strncmp(typeflag, "AFS", 3)) // affects
  {
    int16_t aff_count; // do not change form int16_t
    dc_fread(&aff_count, sizeof(aff_count), 1, fpsave);
    this->affected = {};
    for (int16_t i = 0; i < aff_count; i++)
    {
      affected_type *af = new (std::nothrow) affected_type;
      af->duration_type = 0;
      af->next = this->affected;
      this->affected = af;

      dc_fread(&(af->type), sizeof(af->type), 1, fpsave);
      dc_fread(&(af->duration), sizeof(af->duration), 1, fpsave);
      dc_fread(&(af->modifier), sizeof(af->modifier), 1, fpsave);
      dc_fread(&(af->location), sizeof(af->location), 1, fpsave);
      dc_fread(&(af->bitvector), sizeof(af->bitvector), 1, fpsave);

      affect_modify(this, af->location, af->modifier, af->bitvector, true); // re-affect the char
    }
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }

  while (!strcmp(typeflag, "MPV"))
  { // MobProgVars6
    tempvariable *mpv;
#ifdef LEAK_CHECK
    mpv = (tempvariable *)calloc(1, sizeof(tempvariable));
#else
    mpv = (tempvariable *)dc_alloc(1, sizeof(tempvariable));
#endif
    mpv->name = fread_var_string(fpsave);
    mpv->data = fread_var_string(fpsave);
    mpv->save = 1;
    mpv->next = this->tempVariable;
    this->tempVariable = mpv;
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  if (!strcmp(typeflag, "GLD"))
  {
    dc_fread(&(this->gold_), sizeof(this->gold_), 1, fpsave);
    dc_fread(&typeflag, sizeof(char), 3, fpsave);
  }
  // Add new items in this format
  //  if(!strcmp(typeflag, "XXX"))
  //    do_something

  // Any future additions to this read file will need to be placed LAST

  // at this point, typeflag should = "STP", and we're done reading mob data

  return 1;
}

#ifdef USE_SQL
void save_char_obj_db(CharacterPtr ch)
{
  if (ch == 0)
    return;

  if (ch->isNonPlayer() || ch->getLevel() < 2)
    return;

  // so weapons stop falling off
  SETBIT(this->affected_by, AFF_IGNORE_WEAPON_WEIGHT);

  char_file_u4 uchar;
  time_data tmpage;
  memset(&uchar, 0, sizeof(uchar));
  memset(&tmpage, 0, sizeof(tmpage));

  char_to_store(&uchar, tmpage);

  // if they're in a safe room, save them there.
  // if they're a god, send 'em home
  // otherwise save them in tavern
  if (isSet(DC::getInstance()->world[this->in_room].room_flags, SAFE))
    uchar.load_room = DC::getInstance()->world[this->in_room].number;
  else
    uchar.load_room = real_room(GET_HOME(ch));

  timeval start, finish;

  gettimeofday(&start, nullptr);
  db.save(ch, &uchar);
  gettimeofday(&finish, nullptr);

  int msec = finish.tv_sec * 1000 + finish.tv_usec / 1000;
  msec -= start.tv_sec * 1000 + start.tv_usec / 1000;
  ch->send(QStringLiteral("Save took %1ms\n").arg(msec));

  /*
  if((dc_fwrite(&uchar, sizeof(uchar), 1, fpsave))               &&
     (char_to_store_variable_data(ch, fpsave))                &&
     (ch->save_pc_or_mob_data(fpsave, tmpage))                &&
     (obj_to_store (this->carrying, ch, fpsave, -1))            &&
     (store_worn_eq(ch, fpsave))
    )
  {
    sprintf(log_buf, "mv -f %s %s", strsave, name);
    system(log_buf);
  }
  else
  {
    sprintf(log_buf, "Save_char_obj: %s", strsave);
    ch->send("WARNING: file problem. You did not save!");
    perror(log_buf);
    logentry(log_buf, ANGEL, DC::LogChannel::LOG_BUG);
  }

  REMBIT(this->affected_by, AFF_IGNORE_WEAPON_WEIGHT);
  vault_data *vault;
  if ((vault = has_vault(GET_NAME(ch))))
    save_vault(vault->owner);
  */
}
#endif

// save a character and inventory.
// maybe modify it to save mobs for quest purposes too
void Character::save_char_obj(void)
{
  char_file_u4 uchar = {};
  time_data tmpage;
  FILEPtr fpsave{};
  char strsave[MAX_INPUT_LENGTH] = {0};
  char name[200] = {0};

  memset(&tmpage, 0, sizeof(tmpage));

  if (this->isNonPlayer() || getLevel() < 1)
  {
    return;
  }

  if (getName().isEmpty())
  {
    setName(u"Unknown"_s);
  }

  // TODO - figure out a way for mob's to save...maybe <mastername>.pet ?
  if (DC::getInstance()->cf.bport)
  {
    sprintf(name, "%s/%c/%s", BSAVE_DIR, getNameC()[0], getNameC());
  }
  else
  {
    sprintf(name, "%s/%c/%s", SAVE_DIR, getNameC()[0], getNameC());
  }

  sprintf(strsave, "%s.back", name);

  if (!(fpsave = dc_fopen(strsave, "wb")))
  {
    sendln("Warning!  Did not save.  Could not open file.  Contact a god, do not logoff.");
    char log_buf[MAX_STRING_LENGTH] = {};
    sprintf(log_buf, "Could not open file in save_char_obj. '%s'", strsave);
    perror(log_buf);
    logentry(log_buf, ANGEL, DC::LogChannel::LOG_BUG);
    return;
  }

  SETBIT(affected_by, AFF_IGNORE_WEAPON_WEIGHT); // so weapons stop falling off

  char_to_store(&uchar, tmpage);

  // if they're in a safe room, save them there.
  // if they're a god, send 'em home
  // otherwise save them in tavern

  if (in_room < 1)
  {
    uchar.load_room = START_ROOM;
  }
  else
  {
    if (isSet(DC::getInstance()->world[in_room].room_flags, SAFE))
      uchar.load_room = DC::getInstance()->world[in_room].number;
    else
      uchar.load_room = real_room(GET_HOME(this));
  }

  if ((dc_fwrite(&uchar, sizeof(uchar), 1, fpsave)) &&
      (char_to_store_variable_data(fpsave)) &&
      (save_pc_or_mob_data(fpsave, tmpage)) &&
      (obj_to_store(carrying, this, fpsave, -1)) &&
      (store_worn_eq(this, fpsave)))
  {
    char log_buf[MAX_STRING_LENGTH] = {};
    sprintf(log_buf, "mv -f %s %s", strsave, name);
    system(log_buf);
  }
  else
  {
    char log_buf[MAX_STRING_LENGTH] = {};
    sprintf(log_buf, "Save_char_obj: %s", strsave);
    send("WARNING: file problem. You did not save!");
    perror(log_buf);
    logentry(log_buf, ANGEL, DC::LogChannel::LOG_BUG);
  }

  REMBIT(affected_by, AFF_IGNORE_WEAPON_WEIGHT);
  vault_data *vault;
  if ((vault = has_vault(getName())))
    save_vault(vault->owner);
}

// just error crap to avoid using "goto" like we were
void load_char_obj_error(FILEPtr fpsave, QString strsave)
{
  QString log_buf = QStringLiteral("Load_char_obj: %1").arg(strsave);
  perror(log_buf.toStdString().c_str());
  logentry(log_buf, ANGEL, DC::LogChannel::LOG_BUG);
}

// Load a char and inventory into a new_new ch ure.
load_status_t DC::load_char_obj(class Connection *d, QString name)
{
  if (name.isEmpty())
    return load_status_t::bad_input;

  FILEPtr fpsave{};
  QString strsave;
  char_file_u4 uchar;
  ObjectPtr last_cont = {};

  name[0] = name[0].toUpper();

  auto ch = new Character(this);

  if (d->character)
  {
    free_char(d->character, Trace("load_char_obj"));
  }

  d->character = ch;
  ch->desc = d;

  if (DC::getInstance()->cf.bport)
  {
    strsave = QStringLiteral("%1/%2/%3").arg(BSAVE_DIR).arg(name[0]).arg(name);
  }
  else
  {
    strsave = QStringLiteral("%1/%2/%3").arg(SAVE_DIR).arg(name[0]).arg(name);
  }

  //   stat mystats;
  //  stat(strsave, &mystats);
  //  TODO - Eventually, i'm going to just slurp in the whole file
  //  then parse the memory instead of reading each item from file seperately
  //  Should be much faster and save our HD from turning itself to mush -pir

  if ((fpsave = dc_fopen(strsave.toStdString().c_str(), "rb")) == nullptr)
    return load_status_t::missing;

  if (dc_fread(&uchar, sizeof(uchar), 1, fpsave) == 0)
  {
    load_char_obj_error(fpsave, strsave);
    return load_status_t::error;
  }

  reset_char(ch);

  ch->load(&uchar);
  if (!ch->store_to_char_variable_data(fpsave) ||
      !read_pc_or_mob_data(ch, fpsave, strsave))
  {
    return load_status_t::error;
  }

  if (ch->isPlayer() && ch->player->time.logon < 1117527906)
  {
    do_clearaff(ch, "");
    ch->affected_by[0] = ch->affected_by[1] = 0;
  }

  // stored names only matter for mobs
  if (ch->isPlayer())
  {
    ch->setName(name);
  }

  while (!dc_feof(fpsave))
  {
    last_cont = obj_store_to_char(ch, fpsave, last_cont);
  }

  return load_status_t::success;
}

// read data from file for an item.
ObjectPtr obj_store_to_char(CharacterPtr ch, FILEPtr fpsave, ObjectPtr last_cont)
{
  ObjectPtr obj;
  //  extra_descr_dataPtr new_new_descr;
  //  extra_descr_dataPtr ed, *next_ed;

  int j;
  int nr;
  uint16_t length; // do not change this type
  int wear_pos;
  char mod_type[4];
  char buf[MAX_STRING_LENGTH];

  // read in the standard file data
  obj_file_elem object;
  dc_fread(&object, sizeof(object), 1, fpsave);

  if (dc_feof(fpsave))
    return {};

  // if it's a current object, clone it and continue
  // if it's not, then we need to remove it from the pfile so clone obj 1

  nr = object.item_number;
  if (DC::getInstance()->obj_index.contains(nr))
    obj = clone_object(nr);
  else
    obj = clone_object(1);

  obj->obj_flags.timer = object.timer;
  wear_pos = object.wear_pos;

  // begin sequence find any modifications to the item the person has
  // what happens, is the mods are written in a particular order to the pfile
  // so I only need to go through this once instead of looping through for each
  // one each time.  If we later decide to want to add something else, we just
  // put it at the end of the sequence and all is good.  We keep reading until
  // we hit a STP flag.  If we aren't on STP by the end of the sequence, then
  // something very bad has happened. -pir
  mod_type[3] = 0;
  dc_fread(&mod_type, sizeof(char), 3, fpsave);

  if (!strcmp("EQL", mod_type))
  {
    dc_fread(&obj->obj_flags.eq_level, sizeof(obj->obj_flags.eq_level), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("VA0", mod_type))
  {
    dc_fread(&obj->obj_flags.value[0], sizeof(obj->obj_flags.value[0]), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("VA1", mod_type))
  {
    dc_fread(&obj->obj_flags.value[1], sizeof(obj->obj_flags.value[1]), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("VA2", mod_type))
  {
    dc_fread(&obj->obj_flags.value[2], sizeof(obj->obj_flags.value[2]), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("VA3", mod_type))
  {
    dc_fread(&obj->obj_flags.value[3], sizeof(obj->obj_flags.value[3]), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("EXF", mod_type))
  {
    dc_fread(&obj->obj_flags.extra_flags, sizeof(obj->obj_flags.extra_flags), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("MOF", mod_type))
  {
    dc_fread(&obj->obj_flags.more_flags, sizeof(obj->obj_flags.more_flags), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("TYF", mod_type))
  {
    dc_fread(&obj->obj_flags.type_flag, sizeof(obj->obj_flags.type_flag), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("WEA", mod_type))
  {
    dc_fread(&obj->obj_flags.wear_flags, sizeof(obj->obj_flags.wear_flags), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("SZE", mod_type))
  {
    dc_fread(&obj->obj_flags.size, sizeof(obj->obj_flags.size), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("WEI", mod_type))
  {
    dc_fread(&obj->obj_flags.weight, sizeof(obj->obj_flags.weight), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("AFF", mod_type))
  {
    dc_fread(&obj->num_affects, sizeof(obj->num_affects), 1, fpsave);
    if (obj->affected)
      dc_free(obj->affected);

#ifdef LEAK_CHECK
    obj->affected = (obj_affected_type *)calloc(obj->num_affects, sizeof(obj_affected_type));
#else
    obj->affected = (obj_affected_type *)dc_alloc(obj->num_affects, sizeof(obj_affected_type));
#endif

    for (j = 0; j < obj->num_affects; j++)
    {
      dc_fread(&obj->affected[j].location, sizeof(obj->affected[j].location), 1, fpsave);
      dc_fread(&obj->affected[j].modifier, sizeof(obj->affected[j].modifier), 1, fpsave);
    }

    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("RPR", mod_type))
  {
    obj_affected_type *a;
#ifdef LEAK_CHECK
    a = (obj_affected_type *)calloc(obj->num_affects + 1, sizeof(obj_affected_type));
#else
    a = (obj_affected_type *)dc_alloc(obj->num_affects + 1, sizeof(obj_affected_type));
#endif
    int i;
    for (i = 0; i < obj->num_affects; i++)
    {
      a[i].location = obj->affected[i].location;
      a[i].modifier = obj->affected[i].modifier;
    }
    if (obj->affected)
      dc_free(obj->affected);
    a[i].location = APPLY_DAMAGED;
    dc_fread(&a[i].modifier, sizeof(a[i].modifier), 1, fpsave);
    obj->affected = a;
    obj->num_affects++;
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("NAM", mod_type))
  {
    dc_fread(&length, sizeof(length), 1, fpsave);
    dc_fread(&buf, sizeof(char), length, fpsave);
    buf[length] = '\0';
    obj->Name(buf);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("DES", mod_type))
  {
    dc_fread(&length, sizeof(length), 1, fpsave);
    dc_fread(&buf, sizeof(char), length, fpsave);
    buf[length] = '\0';
    obj->long_description = str_hsh(buf);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("SDE", mod_type))
  {
    dc_fread(&length, sizeof(length), 1, fpsave);
    dc_fread(&buf, sizeof(char), length, fpsave);
    buf[length] = '\0';
    obj->short_description = str_hsh(buf);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("ADE", mod_type))
  {
    dc_fread(&length, sizeof(length), 1, fpsave);
    dc_fread(&buf, sizeof(char), length, fpsave);
    buf[length] = '\0';
    obj->ActionDescription(buf);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("COS", mod_type))
  {
    dc_fread(&obj->obj_flags.cost, sizeof(obj->obj_flags.cost), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("SAV", mod_type))
  {
    dc_fread(&obj->save_expiration, sizeof(uint32_t), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }
  if (!strcmp("SEL", mod_type))
  {
    dc_fread(&obj->no_sell_expiration, sizeof(uint32_t), 1, fpsave);
    dc_fread(&mod_type, sizeof(char), 3, fpsave);
  }

  // TODO - put extra desc support here
  // NEW READS GO HERE

  if (nr == -1)
  {
    extract_obj(obj);
    return last_cont;
  }
  // Handle worn EQ
  if ((wear_pos > -1) && (wear_pos < MAX_WEAR) && (!ch->equipment[wear_pos]) && CAN_WEAR(obj, Character::wear_to_item_wear[wear_pos]))
  {
    ch->equip_char(obj, wear_pos, 1);
    return obj;
  }
  else if ((wear_pos > -1) && (wear_pos < MAX_WEAR) && (!ch->equipment[wear_pos + 1]) && CAN_WEAR(obj, Character::wear_to_item_wear[wear_pos + 1]))
  {
    ch->equip_char(obj, wear_pos + 1, 1);
    return obj;
  }
  else if (object.container_depth == 1 && last_cont)
  {
    // put the eq in a container
    // this code does not currently support containers in containers
    if (ARE_CONTAINERS(last_cont))
    {
      obj_to_obj(obj, last_cont);
      // we don't add weight to the character for containers that are worn
      if (!last_cont->equipped_by && DC::getInstance()->obj_index[last_cont->vnum_].vnum() != 536)
        IS_CARRYING_W(ch) += GET_OBJ_WEIGHT(obj);
    }
    else
    {
      obj_to_char(obj, ch); // just in case
      return last_cont;
    }
  }
  // screw it, just put it in their inventory
  else
  {
    obj_to_char(obj, ch);
    if (wear_pos > -1 && wear_pos < MAX_WEAR)
    {
      SETBIT(ch->affected_by, AFF_ITEM_REMOVE);
    }
    return obj;
  }

  return last_cont;
}

bool obj_to_store(ObjectPtr obj, CharacterPtr ch, FILEPtr fpsave, int wear_pos)
{
  // ObjectPtr tmp;

  if (obj == nullptr)
    return true;

  // recurse down next item in list
  if (!obj_to_store(obj->next_content, ch, fpsave, -1))
    return false;

  // store myself
  if (!put_obj_in_store(obj, ch, fpsave, wear_pos))
    return false;

  // store anything IN myself.  That way they get put back in on read
  if (!obj_to_store(obj->contains, ch, fpsave, -1))
    return false;

  return true;
}

// return true on success
// return false on error
// write one object to file
bool put_obj_in_store(ObjectPtr obj, CharacterPtr ch, FILEPtr fpsave, int wear_pos)
{
  obj_file_elem object;
  ObjectPtr standard_obj = 0;
  uint16_t length = 0; // do not change this type

  memset(&object, 0, sizeof(object));

  if (GET_ITEM_TYPE(obj) == ITEM_NOTE)
    return true;

  if (isSet(obj->obj_flags.extra_flags, ITEM_NOSAVE))
    return true;

  if (isSet(obj->obj_flags.more_flags, ITEM_24H_SAVE))
  {
    // First time we try to save this object we set the
    // expiration to 24 hours from this point
    if (obj->save_expiration == 0)
    {
      obj->save_expiration = time(nullptr) + (60 * 60 * 24);
    }
    else if (time(nullptr) > obj->save_expiration)
    {
      // If the object's window for saving has expired then
      // we don't save it as-if it had ITEM_NOSAVE
      return true;
    }
  }

  if (!DC::getInstance()->obj_index.contains(obj->vnum_) || !DC::getInstance()->obj_index[obj->vnum_].item)
    return true;

  // Set up items saved for all items
  object.version = CURRENT_OBJ_VERSION;
  object.item_number = obj->vnum_;
  object.timer = obj->obj_flags.timer;
  object.wear_pos = wear_pos;
  if (obj->in_obj) // I'm in a container
    object.container_depth = 1;
  else
    object.container_depth = 0;

  // write basic item format to file
  if (!(dc_fwrite(&object, sizeof(object), 1, fpsave)))
    return false;

  // get a pointer to the standard version of this item
  standard_obj = (DC::getInstance()->obj_index[obj->vnum_].item);

  // Begin checking if this item has been modified in any way from the standard
  // If it has, we need to save that particular modification to the file
  // THESE MUST REMAIN IN PROPER ORDER
  // IF YOU HAVE ANYMORE TO ADD, ADD THEM BEFORE THE "STP" FLAG AT END
  /*  if(obj->obj_flags.eq_level    != standard_obj->obj_flags.eq_level)
    {
      dc_fwrite("EQL", sizeof(char), 3, fpsave);
      dc_fwrite(&obj->obj_flags.eq_level, sizeof(obj->obj_flags.eq_level), 1, fpsave);
    }
    if(obj->obj_flags.value[0]    != standard_obj->obj_flags.value[0])
    {
      dc_fwrite("VA0", sizeof(char), 3, fpsave);
      dc_fwrite(&obj->obj_flags.value[0], sizeof(obj->obj_flags.value[0]), 1, fpsave);
    }*/

  if (isSet(obj->obj_flags.more_flags, ITEM_CUSTOM) && obj->obj_flags.value[0] != standard_obj->obj_flags.value[0])
  {
    dc_fwrite("VA0", sizeof(char), 3, fpsave);
    dc_fwrite(&obj->obj_flags.value[0], sizeof(obj->obj_flags.value[0]), 1, fpsave);
  }

  if ((obj->obj_flags.type_flag == ITEM_CONTAINER || obj->obj_flags.type_flag == ITEM_DRINKCON || isSet(obj->obj_flags.more_flags, ITEM_CUSTOM)) && obj->obj_flags.value[1] != standard_obj->obj_flags.value[1])
  {
    dc_fwrite("VA1", sizeof(char), 3, fpsave);
    dc_fwrite(&obj->obj_flags.value[1], sizeof(obj->obj_flags.value[1]), 1, fpsave);
  }

  if ((obj->obj_flags.type_flag == ITEM_DRINKCON || obj->obj_flags.type_flag == ITEM_STAFF || obj->obj_flags.type_flag == ITEM_WAND || isSet(obj->obj_flags.more_flags, ITEM_CUSTOM)) && obj->obj_flags.value[2] != standard_obj->obj_flags.value[2])
  {
    dc_fwrite("VA2", sizeof(char), 3, fpsave);
    dc_fwrite(&obj->obj_flags.value[2], sizeof(obj->obj_flags.value[2]), 1, fpsave);
  }

  if (isSet(obj->obj_flags.more_flags, ITEM_CUSTOM) && obj->obj_flags.value[3] != standard_obj->obj_flags.value[3])
  {
    dc_fwrite("VA3", sizeof(char), 3, fpsave);
    dc_fwrite(&obj->obj_flags.value[3], sizeof(obj->obj_flags.value[3]), 1, fpsave);
  }

  if (obj->obj_flags.extra_flags != standard_obj->obj_flags.extra_flags)
  {
    dc_fwrite("EXF", sizeof(char), 3, fpsave);
    dc_fwrite(&obj->obj_flags.extra_flags, sizeof(obj->obj_flags.extra_flags), 1, fpsave);
  }

  if (isSet(obj->obj_flags.more_flags, ITEM_CUSTOM) && obj->obj_flags.more_flags != standard_obj->obj_flags.more_flags)
  {
    dc_fwrite("MOF", sizeof(char), 3, fpsave);
    dc_fwrite(&obj->obj_flags.more_flags, sizeof(obj->obj_flags.more_flags), 1, fpsave);
  }

  /*
    if(obj->obj_flags.more_flags != standard_obj->obj_flags.more_flags)
    {
      dc_fwrite("MOF", sizeof(char), 3, fpsave);
      dc_fwrite(&obj->obj_flags.more_flags, sizeof(obj->obj_flags.more_flags), 1, fpsave);
    }
    if(obj->obj_flags.type_flag != standard_obj->obj_flags.type_flag)
    {
      dc_fwrite("TYF", sizeof(char), 3, fpsave);
      dc_fwrite(&obj->obj_flags.type_flag, sizeof(obj->obj_flags.type_flag), 1, fpsave);
    }
    if(obj->obj_flags.wear_flags != standard_obj->obj_flags.wear_flags)
    {
      dc_fwrite("WEA", sizeof(char), 3, fpsave);
      dc_fwrite(&obj->obj_flags.wear_flags, sizeof(obj->obj_flags.wear_flags), 1, fpsave);
    }
    if(obj->obj_flags.size != standard_obj->obj_flags.size)
    {
      dc_fwrite("SZE", sizeof(char), 3, fpsave);
      dc_fwrite(&obj->obj_flags.size, sizeof(obj->obj_flags.size), 1, fpsave);
    }

    if(obj->obj_flags.weight != standard_obj->obj_flags.weight)
      {
        dc_fwrite("WEI", sizeof(char), 3, fpsave);
        dc_fwrite(&obj->obj_flags.weight, sizeof(obj->obj_flags.weight), 1, fpsave);
      }


    tmp_weight = obj->obj_flags.weight;
    if(GET_ITEM_TYPE(obj) == ITEM_CONTAINER && (loop_obj = obj->contains)
    && DC::getInstance()->obj_index[obj->item->number].vnum() != 536)
      for (; loop_obj; loop_obj = loop_obj->next_content)
        tmp_weight -= GET_OBJ_WEIGHT(loop_obj);
    if(tmp_weight      != standard_obj->obj_flags.weight)
    {
      dc_fwrite("WEI", sizeof(char), 3, fpsave);
      dc_fwrite(&tmp_weight, sizeof(tmp_weight), 1, fpsave);
    }
    change = (obj->num_affects != standard_obj->num_affects);
    // since they aren't always in the same order (builder might have swapped them in an
    // rsave or something) we have to search through for each one to see if they are there,
    // just in a different spot
    for (iAffect = 0; (iAffect < obj->num_affects) && !change; iAffect++)
    {
      // set it to changed, and if we find it, set it back to unchanged, then continue prior loop
      change = 1;
      for(iAff2 = 0; (iAff2 < obj->num_affects) && change; iAff2++)
        if( (obj->affected[iAffect].location == standard_obj->affected[iAff2].location) ||
            (obj->affected[iAffect].modifier == standard_obj->affected[iAff2].modifier))
          change = 0;
    }
    */
  // Custom objects get all of their affects copied
  if (isSet(obj->obj_flags.more_flags, ITEM_CUSTOM))
  {
    dc_fwrite("AFF", sizeof(char), 3, fpsave);
    dc_fwrite(&obj->num_affects, sizeof(obj->num_affects), 1, fpsave);
    for (int iAffect = 0; iAffect < obj->num_affects; iAffect++)
    {
      dc_fwrite(&obj->affected[iAffect].location, sizeof(obj->affected[iAffect].location), 1, fpsave);
      dc_fwrite(&obj->affected[iAffect].modifier, sizeof(obj->affected[iAffect].modifier), 1, fpsave);
    }
  }
  else
  { // non-custom objects only get the damaged affect copied by way of RPR
    int i;
    for (i = 0; i < obj->num_affects; i++)
    {
      if (obj->affected[i].location == APPLY_DAMAGED)
      {
        dc_fwrite("RPR", sizeof(char), 3, fpsave);
        dc_fwrite(&obj->affected[i].modifier, sizeof(obj->affected[i].modifier), 1, fpsave);
        break; // Fixed!
      }
    }
  }

  if (!obj->Name().isEmpty() && obj->Name() != standard_obj->Name())
  {
    dc_fwrite("NAM", sizeof(char), 3, fpsave);
    length = strlen(qPrintable(obj->Name()));
    dc_fwrite(&length, sizeof(length), 1, fpsave);
    dc_fwrite(qPrintable(obj->Name()), sizeof(char), length, fpsave);
  }
  if (!obj->long_description.isEmpty() && obj->long_description != standard_obj->long_description)
  {
    dc_fwrite("DES", sizeof(char), 3, fpsave);
    length = obj->long_description.size();
    dc_fwrite(&length, sizeof(length), 1, fpsave);
    dc_fwrite(qPrintable(obj->long_description), sizeof(char), length, fpsave);
  }
  if (!obj->short_description.isEmpty() && obj->short_description != standard_obj->short_description)
  {
    dc_fwrite("SDE", sizeof(char), 3, fpsave);
    length = obj->short_description.size();
    dc_fwrite(&length, sizeof(length), 1, fpsave);
    dc_fwrite(qPrintable(obj->short_description), sizeof(char), length, fpsave);
  }
  if (!obj->ActionDescription().isEmpty() && obj->ActionDescription() != standard_obj->ActionDescription())
  {
    dc_fwrite("ADE", sizeof(char), 3, fpsave);
    length = obj->ActionDescription().length();
    dc_fwrite(&length, sizeof(length), 1, fpsave);
    dc_fwrite(obj->ActionDescription().toStdString().c_str(), sizeof(char), length, fpsave);
  }

  if (obj->obj_flags.cost != standard_obj->obj_flags.cost)
  {
    dc_fwrite("COS", sizeof(char), 3, fpsave);
    dc_fwrite(&obj->obj_flags.cost, sizeof(obj->obj_flags.cost), 1, fpsave);
  }

  if (isSet(obj->obj_flags.more_flags, ITEM_24H_SAVE))
  {
    dc_fwrite("SAV", sizeof(char), 3, fpsave);
    dc_fwrite(&obj->save_expiration, sizeof(uint32_t), 1, fpsave);
  }

  if (isSet(obj->obj_flags.more_flags, ITEM_24H_NO_SELL))
  {
    dc_fwrite("SEL", sizeof(char), 3, fpsave);
    dc_fwrite(&obj->no_sell_expiration, sizeof(uint32_t), 1, fpsave);
  }

  // extra descs are a little strange...it's a pointer to a list of them
  // I don't really want to handle this right now, so I'm going to just ignore them now
  // TODO - figure out a way to save extra descs later.  I'll just make them impossible
  // to restring for now

  // THIS IS WHERE YOU SHOULD PUT ANY ADDITIONS TO THE OBJ PFILE THAT NEED TO BE SAVED
  // A CORRESPONDING ENTRY SHOULD BE MADE IN THE READ FUNCTION
  // MAKE SURE YOUR FLAG ISN'T ALREADY USED

  // Stop flag.  This means we are done with this object on the read
  dc_fwrite("STP", sizeof(char), 3, fpsave);

  return true;
}

/*
 * Restore container weights after a save.
 */
void restore_weight(ObjectPtr obj)
{
  ObjectPtr tmp;

  if (obj == nullptr)
    return;
  if (obj->vnum_ == 536)
    return;
  restore_weight(obj->contains);
  restore_weight(obj->next_content);
  for (tmp = obj->in_obj; tmp; tmp = tmp->in_obj)
    GET_OBJ_WEIGHT(tmp) += GET_OBJ_WEIGHT(obj);
}

// Read shared data from pfile
void Character::load(char_file_u4 *st)
{
  clan = st->clan;

  sex = st->sex;
  c_class = st->c_class;
  race = st->race;
  setLevel(st->level);

  hometown = st->hometown;
  if (getLevel() < 11)
    hometown = START_ROOM;

  str = raw_str = st->raw_str;
  intel = raw_intel = st->raw_intel;
  wis = raw_wis = st->raw_wis;
  dex = raw_dex = st->raw_dex;
  con = raw_con = st->raw_con;

  weight = st->weight;
  height = st->height;
  setGold(st->gold);
  plat = st->plat;
  exp = st->exp;
  immune = st->immune;
  resist = st->resist;
  suscept = st->suscept;

  setHP(st->hit);
  raw_hit = st->raw_hit;
  mana = st->mana;
  raw_mana = st->raw_mana;

  // since move and ki don't get "redone" with stat bonuses we need to set the max here
  setMove(st->move);
  max_move = raw_move = st->raw_move;
  ki = st->ki;
  raw_ki = st->raw_ki;

  alignment = st->alignment;
  misc = st->misc;

  hpmetas = st->hpmetas;
  manametas = st->manametas;
  movemetas = st->movemetas;
  acmetas = st->acmetas;
  agemetas = st->agemetas;

  armor = st->armor;
  hitroll = st->hitroll;
  damroll = st->damroll;

  affected_by[0] = st->afected_by;
  affected_by[1] = st->afected_by2;

  /*    i = 0;
      while(st->afected_by[i] != -1) {
         ch->affected_by[i] = st->afected_by[i];
         i++;
      }
      st->afected_by[i] = -1;
  */
  for (auto i = 0; i <= 2; i++)
    conditions[i] = st->conditions[i];

  // it's ok assigning the in_room directly since do_on_login_stuff() will
  // make the actual call to "char_to_room" using this data later
  in_room = real_room(st->load_room);

  if (in_room == DC::NOWHERE)
  {
    if (isImmortalPlayer())
      in_room = real_room(17);
    else
      in_room = real_room(START_ROOM);
  }
}

// copy vital data from a players char-ure to the file ure
// return 'age' of character unmodified
void Character::char_to_store(char_file_u4 *st, time_data &tmpage)
{
  QVector<ObjectPtr> char_eq(MAX_WEAR);

  // Remove all the eq and store it in temp storage
  for (auto i = 0; i < char_eq.size(); ++i)
  {
    if (equipment[i])
      char_eq[i] = unequip_char(i, true);
    else
      char_eq[i] = {};
  }

  // Unaffect everything a character can be affected by spell-wise
  for (auto af = affected; af; af = af->next)
  {
    affect_modify(this, af->location, af->modifier, af->bitvector, false);
  }

  st->sex = sex;
  st->c_class = c_class;
  st->race = race;
  st->level = getLevel();

  st->raw_str = raw_str;
  st->raw_intel = raw_intel;
  st->raw_wis = raw_wis;
  st->raw_dex = raw_dex;
  st->raw_con = raw_con;

  st->mana = mana;
  st->raw_mana = raw_mana;
  st->hit = getHP();
  st->raw_hit = raw_hit;
  st->move = move_;
  st->raw_move = raw_move;
  st->ki = ki;
  st->raw_ki = raw_ki;

  st->weight = weight;
  st->height = height;
  for (auto i = 0; i < 3; ++i)
    st->conditions[i] = conditions[i];

  st->hometown = hometown;

  //  gets set outside
  //  st->load_room = DC::getInstance()->world[in_room].number;

  //  st->gold      = getGold();
  st->gold = 0; // Moved
  st->plat = plat;
  st->exp = exp;
  st->immune = immune;
  st->resist = resist;
  st->suscept = suscept;
  st->alignment = alignment;
  st->misc = misc;

  st->hpmetas = hpmetas;
  st->manametas = manametas;
  st->movemetas = movemetas;
  st->clan = clan;

  // make sure rest of unused are set to 0
  for (auto i = 0; i < 3; ++i)
    st->extra_ints[i] = {};

  if (this->isNonPlayer())
  {
    st->armor = armor;
    st->hitroll = hitroll;
    st->damroll = damroll;
    st->afected_by = affected_by[0];
    st->afected_by2 = affected_by[1];
    //  x=0;
    //  while(afected_by[x] != -1) {
    //     st->afected_by[x] = affected_by[x];
    //     x++;
    //  }
    //  st->afected_by[x] = -1;
  }
  else
  {
    switch (c_class)
    {
    case CLASS_MAGE:
      st->armor = 150;
      break;
    case CLASS_DRUID:
      st->armor = 140;
      break;
    case CLASS_CLERIC:
      st->armor = 130;
      break;
    case CLASS_ANTI_PAL:
      st->armor = 120;
      break;
    case CLASS_THIEF:
      st->armor = 110;
      break;
    case CLASS_BARD:
      st->armor = 100;
      break;
    case CLASS_BARBARIAN:
      st->armor = 80;
      break;
    case CLASS_RANGER:
      st->armor = 60;
      break;
    case CLASS_PALADIN:
      st->armor = 40;
      break;
    case CLASS_WARRIOR:
      st->armor = 20;
      break;
    case CLASS_MONK:
      st->armor = 0;
      break;
    default:
      st->armor = 100;
      break;
    }
    st->hitroll = 0;
    st->damroll = 0;
    st->afected_by = 0;
    st->afected_by2 = 0;
    st->acmetas = acmetas;
    st->agemetas = agemetas;
    tmpage = player->time;
  }

  // re-affect the character with spells
  for (auto af = affected; af; af = af->next)
  {
    affect_modify(this, af->location, af->modifier, af->bitvector, true);
  }

  // re-equip the character with his eq
  for (auto i = 0; i < MAX_WEAR; i++)
  {
    if (char_eq[i])
      equip_char(char_eq[i], i, 1);
  }
}
