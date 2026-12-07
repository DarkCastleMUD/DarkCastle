/***************************************************************************
 *  file: act_info.c , Implementation of commands.         Part of DIKUMUD *
 *  Usage : Informative commands.                                          *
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
#include <stdio.h>
#include <cstring>

#include "DC/DC.h"
#include "DC/character.h"
#include "DC/db.h" // help_index_element
#include "DC/returnvals.h"
#include "DC/common.h"
#include "DC/structs.h"

/* Used for "who" */
int max_who = 0;

/* extern functions */

void page_string(class Connection *d, const char *str, int keep_internal);

int do_levels(CharacterPtr ch, const char *argument, cmd_t cmd)
{
  int i;
  char buf[MAX_STRING_LENGTH];

  if (ch->isNonPlayer())
  {
    ch->sendln("You ain't nothin' but a hound-dog.");
    return ReturnValue::eSUCCESS;
  }

  buf[0] = '\0';

  for (i = 1; i <= DC::MAX_MORTAL_LEVEL; i++)
    sprintf(buf + strlen(buf), "[%2d] %9d\n", i, exp_table[i]);

  page_string(ch->desc, buf, 1);
  return ReturnValue::eSUCCESS;
}
