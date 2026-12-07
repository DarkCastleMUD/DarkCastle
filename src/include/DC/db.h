#pragma once
/***************************************************************************
 *  file: db.h , Database module.                          Part of DIKUMUD *
 *  Usage: Loading/Saving chars booting world.                             *
 *  Copyright (C) 1990, 1991 - see 'license.doc' for complete information. *
 *                                                                         *
 *  Copyright (C) 1992, 1993 Michael Chastain, Michael Quan, Mitchell Tse  *
 *  Performance optimization and bug fixes by MERC Industries.             *
 *  You can use our stuff in any way you like whatsoever so long as ths   *
 *  copyright notice remains intact.  If you like it please drop a line    *
 *  to mec@garnet.berkeley.edu.                                            *
 *                                                                         *
 *  This is free software and you are benefitting.  We hope that you       *
 *  share your changes too.  What goes around, comes around.               *
 ***************************************************************************/
/* $Id: db.h,v 1.40 2012/02/08 22:54:25 jhhudso Exp $ */
#include <qchar.h>
#include <qmap.h>
#include <qobject.h>
#include <qstring.h>
#include <qtmetamacros.h>
#include <qtypes.h>
#include <stdint.h>
#include <ctime>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <QDateTime>
#include <limits>

#include "DC/dcstdio.h"
#include "DC/character.h"
#include "DC/DC.h"
#include "DC/Index.h"
#include "DC/Trace.h"
#include "DC/class.h"
#include "DC/obj.h"
#include "DC/room.h"
#include "DC/structs.h"

class QTextStream;
class skill_quest;

class error_eof
{
};
class error_negative_int
{
};
class error_range_int
{
};
class error_range_under
{
};
class error_range_over
{
};

const quint64 WORLD_MAX_ROOM = 50000ULL; // should never get this high...
                                         // it's just to keep builders/imps from
                                         // doing a 'goto 1831919131928' and
                                         // creating it

const int VERSION_NUMBER = 2; /* used for changing pfile format */

/* ban system stuff */

#define BAN_NOT 0
#define BAN_NEW 1
#define BAN_SELECT 2
#define BAN_ALL 3

#define BANNED_FILE "banned"

#define BANNED_SITE_LENGTH 100

class ban_list_element
{
public:
  char site[BANNED_SITE_LENGTH + 1];
  int type;
  time_t date;
  char name[100];
  ban_list_element *next;
};

extern std::vector<std::string> continent_names;

enum Continents
{
  NO_CONTINENT = 1,    // 1
  SORPIGAL_CONTINENT,  // 2
  FAR_REACH,           // 3
  DIAMOND_ISLE,        // 4
  UNDERDARK,           // 5
  BEHIND_THE_MIRROR,   // 6
  PLANES_OF_EXISTANCE, // 7
  FORBIDDEN_ISLAND,    // 8
  OTHER_CONTINENT,     // 9
  MAX_CONTINENTS       // for iteration
};

class LegacyFile : public QObject
{
  Q_OBJECT
public:
  LegacyFile(QString directory, QString filename, QString error_message);
  ~LegacyFile();
  FILEPtr openFile(void);
  bool backupFile(void);
  bool isOpen(void)
  {
    if (!file_handle_ || dc_feof(file_handle_) || dc_ferror(file_handle_))
    {
      return false;
    }
    return true;
  }
  FILEPtr file_handle_;
  QString directory_;
  QString filename_;
  QString filepath_;
  QString error_message_;

private:
};

class LegacyFileWorld : public LegacyFile
{
public:
  LegacyFileWorld(QString filename)
      : LegacyFile("", filename, "Unable to open world file '%1")
  {
  }
  ~LegacyFileWorld()
  {
    if (file_handle_)
    {
      dc_fprintf(file_handle_, "$~\n");
    }
  }
};

/* public procedures in db.c */
world_file_list_itemPtr one_new_world_file_item(QString filename);
bool can_modify_this_room(CharacterPtr ch, room_t room);
bool can_modify_room(CharacterPtr ch, room_t room);
bool can_modify_mobile(CharacterPtr ch, room_t room);
bool can_modify_object(CharacterPtr ch, room_t room);

void write_one_room(LegacyFile &fl, int nr);
void write_mobile(LegacyFile &lf, CharacterPtr mob);
void write_object(LegacyFile &lf, ObjectPtr obj);
void write_mprog_recur(FILEPtr fl, mob_prog_data *mprg, bool mob);
int load_new_help(FILEPtr fl, int reload = 0, CharacterPtr ch = nullptr);
int count_hash_records(FILEPtr fl);
void load_hints();
void write_wizlist(std::stringstream &filename);
void write_wizlist(std::string filename);
void write_wizlist(const char filename[]);

auto &operator<<(auto &out, const obj_flag_data &of)
{
  out << of.type_flag << " " << of.extra_flags << " " << of.wear_flags << " " << of.size << "\n";
  out << of.value[0] << " " << of.value[1] << " " << of.value[2] << " " << of.value[3] << " " << of.eq_level << "\n";
  out << of.weight << " " << of.cost << " " << of.more_flags << "\n";
  return out;
}

auto &operator<<(auto &out, ex_descriptions_t ex_descriptions)
{
  for (const auto &[keyword, description] : ex_descriptions.asKeyValueRange())
  {
    out << "E\n";
    string_to_file(out, keyword);
    string_to_file(out, description);
  }
  return out;
}

void affects_to_file(auto &out, ObjectPtr obj)
{
  for (int i = 0; i < obj->num_affects; i++)
  {
    out << "A\n";
    out << obj->affected[i].location << " " << obj->affected[i].modifier << "\n";
  }
}

auto &operator<<(auto &out, mob_prog_data *mobprogs)
{
  if (mobprogs)
  {
    write_mprog_recur(out, mobprogs, false);
    out << "|\n";
  }
  return out;
}

void write_object(ObjectPtr obj, auto &out)
{
  out << QStringLiteral("#%1\n").arg(obj->vnum_);
  string_to_file(out, obj->Name());
  string_to_file(out, obj->short_description);
  string_to_file(out, obj->long_description);
  string_to_file(out, obj->ActionDescription());
  out << obj->obj_flags;
  out << obj->ex_descriptions;
  affects_to_file(out, obj);
  out << DC::getInstance()->obj_index[obj->vnum_].mobprogs;
  out << "S\n";
}

auto &operator<<(auto &out, const Room &room)
{
  auto temp_room_flags = room.room_flags;
  if (room.iFlags)
  {
    REMOVE_BIT(temp_room_flags, room.iFlags);
  }

  if (!DC::getInstance()->rooms.contains(room.number))
    return out;

  out << "#" << room.number << "\n";
  string_to_file(out, room.name);
  string_to_file(out, room.description);

  out << room.zone << " " << room.room_flags << " " << room.sector_type << "\n";

  /* exits */
  for (int b = 0; b <= 5; b++)
  {
    if (!(room.dir_option[b]))
      continue;
    out << "D" << b << "\n";
    if (!room.dir_option[b]->general_description.isEmpty())
      string_to_file(out, room.dir_option[b]->general_description);
    else
      out << "~\n"; // print blank
    if (!room.dir_option[b]->keyword.isEmpty())
      string_to_file(out, room.dir_option[b]->keyword);
    else
      out << "~\n"; // print blank
    out << room.dir_option[b]->exit_info << " " << room.dir_option[b]->key << " " << room.dir_option[b]->to_room << "\n";
  } /* exits */

  /* extra descriptions */
  for (const auto &[keyword, description] : room.ex_descriptions.asKeyValueRange())
  {
    out << "E\n";
    if (!keyword.isEmpty())
      string_to_file(out, keyword);
    else
      out << "~\n"; // print blank
    if (!description.isEmpty())
      string_to_file(out, description);
    else
      out << "~\n"; // print blank
  } /* extra descriptions */

  deny_data *deni;
  for (deni = room.denied; deni; deni = deni->next)
  {
    out << "B\n"
        << deni->vnum << "\n";
  }

  // Write out allowed classes if any
  for (int i = 0; i < CLASS_MAX; i++)
  {
    if (room.allow_class[i] == true)
    {
      out << "C" << i << "\n";
    }
  }

  out << "S\n";
  return out;
}

void load_emoting_objects(void);
int create_entry(char *name);
void zone_update(void);
void init_char(CharacterPtr ch);
void clear_object(ObjectPtr obj);
void reset_char(CharacterPtr ch);
void free_char(CharacterPtr ch, Trace trace = Trace("Unknown"));
room_t real_room(room_t virt);
char *fread_string(QTextStream &stream, bool hasher, bool *ok = nullptr);
QString fread_qstring(QTextStream &stream, bool *ok = nullptr);
QString fread_qstring(FILEPtr stream, bool *ok = nullptr);
char *fread_string(FILEPtr fl, int hasher);
char *fread_string(std::ifstream &in, int hasher);
char *fread_word(FILEPtr, int);
QString fread_word(QTextStream &);
void delete_item_from_index(vnum_t vnum);
void delete_mob_from_index(vnum_t vnum);
QString qDebugQTextStreamLine(QTextStream &stream, QString message = "Current line");
quint64 countMobsInWorld(quint64 vnum);

int64_t fread_int(FILEPtr fl, int64_t minval, int64_t maxval, bool warnings = true);
int64_t fread_int(std::ifstream &in, int64_t beg_range, int64_t end_range);
template <typename T>
T fread_int(QTextStream &in)
{
  T number;
  in >> number >> Qt::ws;
  return number;
}

quint64 fread_uint(FILEPtr fl, quint64 minval = std::numeric_limits<quint64>::min(), quint64 maxval = std::numeric_limits<quint64>::max());
quint64 fread_uint(auto &in)
{
  quint64 val;
  in >> val;
  return val;
}

char fread_char(FILEPtr fl);
char fread_char(QTextStream &fl);
int fread_bitvector(FILEPtr fl, int32_t minval, int32_t maxval);
int fread_bitvector(std::ifstream &fl, int32_t minval, int32_t maxval);
template <class T>
T fread_bitvector(auto &in)
{
  auto value = fread_uint(in);
  T flags = T::fromInt(value);

  return flags;
}

void write_object_csv(ObjectPtr obj, std::ofstream &fout);
extern skill_quest *skill_list;
#define REAL 0
#define VIRTUAL 1

ObjectPtr clone_object(int nr);
void randomize_object(ObjectPtr obj);
std::ofstream &operator<<(std::ofstream &out, ObjectPtr obj);
std::ifstream &operator>>(std::ifstream &in, ObjectPtr obj);
void copySaveData(ObjectPtr new_obj, ObjectPtr obj);
bool verify_item(ObjectPtr *obj);
bool fullItemMatch(ObjectPtr obj, ObjectPtr obj2);
bool has_random(ObjectPtr obj);
FILEPtr legacyFileOpen(QString directory, QString filename, QString error_message);
void load_messages(const char *file, int base = 0);
void boot_social_messages(void);
void boot_clans(void);
void assign_clan_rooms(void);

extern time_t start_time; /* mud start time */

class pulse_data
{ /* list for keeping tract of 'pulsing' chars */
public:
  CharacterPtr thechar;
  pulse_data *next;
};

class help_index_element
{
public:
  char *keyword;
  int32_t pos;
};

extern int exp_table[61 + 1];

#define WORLD_FILE_MODIFIED 1
#define WORLD_FILE_IN_PROGRESS 1 << 1
#define WORLD_FILE_READY 1 << 2
#define WORLD_FILE_APPROVED 1 << 3

int fwrite_string(char *buf, FILEPtr fl);
int fwrite_string(QString buf, FILEPtr fl);

template <typename T>
typename T::const_iterator const find_file_list(T &file_list, vnum_t vnum)
{
  return std::find_if(file_list.cbegin(), file_list.cend(), [&vnum](const auto &entry)
                      { 
                      if (entry->vnums().contains(vnum))
                      {
                      assert (entry->vnums()[vnum]);
                      return true;
                      }
                      else
                      {
                      return false;
                      } });
}

template <typename T>
typename T::const_iterator const do_find_file_list(CharacterPtr ch, T &file_list, vnum_t vnum)
{
  const auto &it = find_file_list(file_list, vnum);
  if (it == file_list.cend())
  {
    ch->sendln("That range doesn't seem to exist...tell an imp.");
  }
  return it;
}