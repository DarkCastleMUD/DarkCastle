
#include <qcompare.h>
#include <qsharedpointer.h>
#include <assert.h>
#include <qbytearray.h>
#include <qchar.h>
#include <qcontainerfwd.h>
#include <qcryptographichash.h>
#include <qdebug.h>
#include <qfile.h>
#include <qflags.h>
#include <qiodevicebase.h>
#include <qiterator.h>
#include <qjsondocument.h>
#include <qjsonobject.h>
#include <qlist.h>
#include <qmap.h>
#include <qmetatype.h>
#include <qminmax.h>
#include <qobject.h>
#include <qrandom.h>
#include <qsavefile.h>
#include <qstring.h>
#include <qswap.h>
#include <qtestcase.h>
#include <qtestdata.h>
#include <qtextstream.h>
#include <qtmetamacros.h>
#include <qtypeinfo.h>
#include <qtypes.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <QTest>
#include <QtLogging>
#include <cstdlib>
#include <expected>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DC/Index.h"
#include "DC/utility.h"
#include "DC/comm.h"
#include "DC/handler.h"
#include "DC/db.h"
#include "DC/spells.h"
#include "DC/vault.h"
#include "DC/terminal.h"
#include "DC/connect.h"
#include "DC/DC.h"
#include "DC/affect.h"
#include "DC/character.h"
#include "DC/class.h"
#include "DC/common.h"
#include "DC/dcstdio.h"
#include "DC/interp.h"
#include "DC/levels.h"
#include "DC/obj.h"
#include "DC/returnvals.h"
#include "DC/room.h"
#include "DC/shop.h"
#include "DC/weather.h"
#include "DC/sustain.h"

using namespace std::literals;

#define STRING_LITERAL1 "$00$11$22$33$44$55$66$77$88$99$II$LL$**$RR$BB$$"
#define STRING_LITERAL1_NOCOLOR "0123456789IL*RB$"
#define STRING_LITERAL1_COLOR BLACK "0" BLUE "1" GREEN "2" CYAN "3" RED "4" YELLOW "5" PURPLE "6" GREY "7" \
                                    "8"                                                                    \
                                    "9" INVERSE "I" FLASH "L"                                              \
                                    "*" NTEXT "R" BOLD "B"                                                 \
                                    "$"
#define STRING_LITERAL2 "$0$1$2$3$4$5$6$7$8$9$I$L$*$R$B"
#define STRING_LITERAL3 ""
#define STRING_LITERAL4 "$"
#define STRING_LITERAL5 "test"
#define STRING_LITERAL6 "$z$>$;"

QString Character::get_parsed_legacy_prompt_variable(QString var)
{
  auto saved_prompt = getPrompt();

  setPrompt(var);
  QString str = createPrompt();
  setPrompt(saved_prompt);
  return str;
}

class TestDC : public QObject
{
  Q_OBJECT

public:
  TestDC()
  {
    qSetMessagePattern(QStringLiteral("%{if-category}%{category}:%{endif}%{function}:%{line}:%{message}"));
  }
  QByteArray checksumFile(QString filename)
  {
    QFile file(filename);
    if (!file.open(QIODeviceBase::ReadOnly))
      qFatal("Unable to read %s", qPrintable(filename));
    QCryptographicHash file_hash(QCryptographicHash::Algorithm::Sha512);
    file_hash.addData(file.readAll());
    return file_hash.result();
  }

private:
  enum class VariableType
  {
    C_STRING,
    STD_STRING,
    QSTRING
  };

private slots:

  void test_double_dollars_qstring()
  {
    QString source = QStringLiteral("abc$def$12");
    QString destination = double_dollars(source);
    QCOMPARE(destination, QStringLiteral("abc$$def$$12"));
  }

  void test_nocolor_strlen_data()
  {
    QTest::addColumn<VariableType>("type");
    QTest::addColumn<QString>("string_literal");
    QTest::addColumn<size_t>("expected");

    QTest::newRow("C string test1") << VariableType::C_STRING << STRING_LITERAL1 << 16UL;
    QTest::newRow("C string test2") << VariableType::C_STRING << STRING_LITERAL2 << 0UL;
    QTest::newRow("C string test3") << VariableType::C_STRING << STRING_LITERAL3 << 0UL;
    QTest::newRow("C string test4") << VariableType::C_STRING << STRING_LITERAL4 << 1UL;
    QTest::newRow("C string test5") << VariableType::C_STRING << STRING_LITERAL5 << 4UL;
    QTest::newRow("C string test6") << VariableType::C_STRING << STRING_LITERAL6 << 6UL;

    QTest::newRow("QString test1") << VariableType::QSTRING << QStringLiteral(STRING_LITERAL1) << 16UL;
    QTest::newRow("QString test2") << VariableType::QSTRING << QStringLiteral(STRING_LITERAL2) << 0UL;
    QTest::newRow("QString test3") << VariableType::QSTRING << QStringLiteral(STRING_LITERAL3) << 0UL;
    QTest::newRow("QString test4") << VariableType::QSTRING << QStringLiteral(STRING_LITERAL4) << 1UL;
    QTest::newRow("QString test5") << VariableType::QSTRING << QStringLiteral(STRING_LITERAL5) << 4UL;
    QTest::newRow("QString test6") << VariableType::QSTRING << QStringLiteral(STRING_LITERAL6) << 6UL;
  }

  void test_nocolor_strlen()
  {
    QFETCH(VariableType, type);
    QFETCH(QString, string_literal);
    QFETCH(size_t, expected);

    if (type == VariableType::C_STRING)
    {
      QCOMPARE(nocolor_strlen(string_literal), expected);
    }
    else if (type == VariableType::QSTRING)
    {
      QCOMPARE(nocolor_strlen(QString(string_literal)), expected);
    }
  }

  void test_handle_ansi()
  {
    DC::config cf;
    cf.sql = false;

    DC dc(cf);
    std::unique_ptr<Character> ch = std::make_unique<Character>(&dc);
    std::unique_ptr<Player> player = std::make_unique<Player>();
    ch->player = player.get();
    ch->setType(Character::Type::Player);
    ch->do_toggle({"ansi"});
    QVERIFY(isSet(ch->player->toggles, Player::PLR_ANSI));
    QCOMPARE(handle_ansi(QStringLiteral(STRING_LITERAL1), ch.get()), QStringLiteral(STRING_LITERAL1_COLOR));

    ch->do_toggle({"ansi"});
    QVERIFY(!isSet(ch->player->toggles, Player::PLR_ANSI));
    QCOMPARE(handle_ansi(QStringLiteral(STRING_LITERAL1), ch.get()), QStringLiteral(STRING_LITERAL1_NOCOLOR));
  }

  void test_restore_color_after_reset()
  {
    QCOMPARE(restore_color_after_reset(u"a $B$4flaming$R chicken"_s, u"$2$B"_s), u"a $B$4flaming$R$2$B chicken"_s);
    QCOMPARE(restore_color_after_reset(u"$$R stays escaped"_s, u"$2$B"_s), u"$$R stays escaped"_s);
    QCOMPARE(restore_color_after_reset(u"$$$R"_s, u"$2$B"_s), u"$$$R$2$B"_s);
    QCOMPARE(restore_color_after_reset(u"no codes"_s, u"$2$B"_s), u"no codes"_s);
    QCOMPARE(restore_color_after_reset(u"trailing $"_s, u"$2$B"_s), u"trailing $"_s);
  }

  void test_next_page_data()
  {
    QTest::addColumn<QByteArray>("suffix");
    QTest::newRow("plain") << QByteArray();
    QTest::newRow("colour heavy") << QByteArray("$B$4").repeated(100);
  }

  void test_next_page()
  {
    QFETCH(QByteArray, suffix);
    QByteArray text;
    for (int i = 1; i <= 30; i++)
    {
      text += "Short line of text number " + QByteArray::number(i) + suffix + "\n";
    }
    const char *page2 = next_page(text.constData());
    QVERIFY(page2 != nullptr);
    QCOMPARE(page2 - text.constData(), text.indexOf("Short line of text number 23"));
  }

  // Copied From https://github.com/DarkCastleMUD/DarkCastle/pull/296 by joelstiller
  void test_create_money_piles_data()
  {
    QTest::addColumn<quint64>("amount");
    QTest::addColumn<qsizetype>("expected_piles");
    QTest::newRow("small") << Q_UINT64_C(1000) << qsizetype(1);
    QTest::newRow("int32 max") << Q_UINT64_C(2147483647) << qsizetype(1);
    QTest::newRow("3 billion") << Q_UINT64_C(3000000000) << qsizetype(2);
    QTest::newRow("5 billion") << Q_UINT64_C(5000000000) << qsizetype(3);
  }

  // Modified From https://github.com/DarkCastleMUD/DarkCastle/pull/296 by joelstiller
  void test_create_money_piles()
  {
    QFETCH(quint64, amount);
    QFETCH(qsizetype, expected_piles);
    DC::config cf;
    cf.sql = false;
    DC dc(cf);

    auto piles = create_money(amount);
    QCOMPARE(piles.size(), expected_piles);
    quint64 total = 0;
    for (const auto &pile : piles)
    {
      QVERIFY(pile != nullptr);
      QVERIFY(pile->obj_flags.value[0] > 0);
      total += pile->obj_flags.value[0];
    }
    QCOMPARE(total, amount);
  }

  void test_str_dup0()
  {
    std::unique_ptr<char, decltype(std::free) *> new_string = {str_dup0(STRING_LITERAL1), std::free};
    QVERIFY(new_string.get() != nullptr);
    QCOMPARE(strlen(new_string.get()), strlen(STRING_LITERAL1));

    QCOMPARE(str_dup0(nullptr), nullptr);
  }

  void test_str_dup()
  {
    std::unique_ptr<char, decltype(std::free) *> new_string = {str_dup(STRING_LITERAL1), std::free};
    QVERIFY(new_string.get() != nullptr);
    QCOMPARE(strlen(new_string.get()), strlen(STRING_LITERAL1));
    // causes expected crash
    // QCOMPARE(str_dup(nullptr), nullptr);
  }

  void test_dice()
  {
    QRandomGenerator rng(0);
    QCOMPARE(dice(4, 10, &rng), 11);
    QCOMPARE(dice(10, 4, &rng), 28);
    QCOMPARE(dice(0, 0, &rng), 1);
    QCOMPARE(dice(1, 0, &rng), 1);
    QCOMPARE(dice(0, 1, &rng), 0);
  }

  void test_str_cmp()
  {
    QVERIFY(str_cmp("ABC123", "abc123") == 0);
    QVERIFY(str_cmp("abc123", "abc123") == 0);
    QVERIFY(str_cmp("ABC123", "ABC123") == 0);
    QVERIFY(str_cmp("XYZ987", "ABC123") != 0);
  }

  void test_space_to_underscore()
  {
    QCOMPARE(space_to_underscore(QStringLiteral("  this is a test  ")), "__this_is_a_test__");
    QCOMPARE(space_to_underscore(std::string("  this is a test  ")), "__this_is_a_test__");
  }

  void test_last_argument_data()
  {
    QTest::addColumn<QString>("input");
    QTest::addColumn<QString>("last");
    QTest::addColumn<QString>("rest");

    QTest::newRow("skill and amount") << u"second_attack 100"_s << u"100"_s << u"second_attack"_s;
    QTest::newRow("multi-word skill") << u"free animal 100"_s << u"100"_s << u"free animal"_s;
    QTest::newRow("single word") << u"tame"_s << u"tame"_s << QString();
    QTest::newRow("padded") << u"  dual_wield   100  "_s << u"100"_s << u"dual_wield"_s;
    QTest::newRow("empty") << QString() << QString() << QString();
  }

  void test_last_argument()
  {
    QFETCH(QString, input);
    QFETCH(QString, last);
    QFETCH(QString, rest);

    auto [result_last, result_rest] = last_argument(input);
    QCOMPARE(result_last, last);
    QCOMPARE(result_rest, rest);
  }

  void test_str_nospace()
  {
    std::unique_ptr<char, decltype(std::free) *> result = {str_nospace("  this is a test  "), std::free};
    QVERIFY(result.get());
    QCOMPARE(result.get(), "__this_is_a_test__");
  }

  void test_str_nosp_cmp_c_string()
  {
    QCOMPARE(str_nosp_cmp("  this is a test  ", "__this_is_a_test__"), 0);
  }

  void test_str_nosp_cmp_qstring()
  {
    QCOMPARE(str_nosp_cmp(QStringLiteral("  this is a test  "), QStringLiteral("__this_is_a_test__")), 0);
  }

  void test_str_n_nosp_cmp_c_string()
  {
    QCOMPARE(str_n_nosp_cmp("  this is a test  ABC", "__THIS_IS_A_test__XYZ", 18), 0);
  }

  void test_str_n_nosp_cmp_begin()
  {
    QCOMPARE(str_n_nosp_cmp_begin(std::string("  this is a test  "), std::string("__THIS_IS_A_test__")), MatchType::Exact);
    QCOMPARE(str_n_nosp_cmp_begin(std::string("  that is a test  "), std::string("__THIS_IS_A_test__")), MatchType::Failure);
    QCOMPARE(str_n_nosp_cmp_begin(std::string("  this is a"), std::string("__THIS_IS_A_test__XYZ")), MatchType::Subset);

    QCOMPARE(str_n_nosp_cmp_begin(QStringLiteral("  this is a test  "), QStringLiteral("__THIS_IS_A_test__")), MatchType::Exact);
    QCOMPARE(str_n_nosp_cmp_begin(QStringLiteral("  that is a test  "), QStringLiteral("__THIS_IS_A_test__")), MatchType::Failure);
    QCOMPARE(str_n_nosp_cmp_begin(QStringLiteral("  this is a"), QStringLiteral("__THIS_IS_A_test__XYZ")), MatchType::Subset);
  }

  void test_update_character_singing()
  {
    DC::config cf;
    cf.sql = false;

    DC dc(cf);
    dc.boot_db();
    dc.random_ = QRandomGenerator(0);

    auto ch = new Character(&dc);
    ch->setName(QStringLiteral("Testsing"));
    ch->in_room = 3;
    ch->height = 72;
    ch->weight = 150;
    auto player = new Player;
    ch->player = player;
    ch->setType(Character::Type::Player);
    auto conn = new Connection;
    conn->descriptor = 1;
    conn->character = ch;
    ch->desc = conn;
    dc.character_list.insert(ch);
    ch->do_on_login_stuff();

    QVERIFY(ch->isPlayer());
    QVERIFY(ch->isMortalPlayer());
    QVERIFY(!ch->isImmortalPlayer());
    QVERIFY(!ch->isNonPlayer());
    QVERIFY(!dc.character_list.empty());

    ch->setPosition(position_t::DEAD);
    do_sing(ch, str_hsh("'flight of the bumblebee'"));
    QCOMPARE(conn->output, "Lie still; you are DEAD.\n");
    conn->output = {};

    ch->setPosition(position_t::STANDING);
    do_sing(ch, str_hsh("'flight of the bumblebee'"));
    QCOMPARE(conn->output, "You raise your clear (?) voice towards the sky.\n");
    conn->output = {};
    QVERIFY(ch->songs.empty());

    skill_results_t results = find_skills_by_name("flight_of_the_bumblebee");
    QVERIFY(!results.empty());
    QVERIFY(results.size() == 1);
    auto skillnum = results.first();
    QCOMPARE(ch->has_skill(skillnum), 0);
    ch->learn_skill(skillnum, 1, 100);
    QCOMPARE(ch->has_skill(skillnum), 1);

    do_sing(ch, str_hsh("'flight of the bumblebee'"));
    QCOMPARE(conn->output, "You raise your clear (?) voice towards the sky.\n");
    conn->output = {};
    QVERIFY(ch->songs.empty());

    ch->setClass(10);
    do_sing(ch, str_hsh("'flight of the bumblebee'"));
    QCOMPARE(conn->output, "You do not have enough ki!\n");
    conn->output = {};
    QVERIFY(ch->songs.empty());

    ch->setLevel(60);
    ch->intel = 25;
    redo_ki(ch);
    ch->ki = ki_limit(ch);
    do_sing(ch, str_hsh("'flight of the bumblebee'"));
    QCOMPARE(conn->output, "You feel more competent in your flight of the bumblebee ability. It increased to 2 out of 75.\nYou forgot the words!\n");
    conn->output = {};
    QVERIFY(ch->songs.empty());

    do_sing(ch, str_hsh("'flight of the bumblebee'"));
    QCOMPARE(conn->output, "You begin to sing a lofty song...\n");
    conn->output = {};
    QVERIFY(!ch->songs.empty());

    do_sing(ch, str_hsh("'flight of the bumblebee'"));
    QCOMPARE(conn->output, "You are already in the middle of another song!\n");
    conn->output = {};
    QVERIFY(!ch->songs.empty());

    update_bard_singing();
    QVERIFY(!ch->songs.empty());
    QCOMPARE(conn->output, "Singing [flight of the bumblebee]: * * * * \n");
    conn->output = {};

    update_bard_singing();
    QVERIFY(!ch->songs.empty());
    QCOMPARE(conn->output, "Singing [flight of the bumblebee]: * * * \n");
    conn->output = {};

    update_bard_singing();
    QVERIFY(!ch->songs.empty());
    QCOMPARE(conn->output, "Singing [flight of the bumblebee]: * * \n");
    conn->output = {};

    update_bard_singing();
    QVERIFY(!ch->songs.empty());
    QVERIFY(!ch->affected_by_spell(SKILL_SONG_FLIGHT_OF_BEE));
    QVERIFY(!IS_AFFECTED(ch, AFF_FLYING));
    QCOMPARE(conn->output, "Singing [flight of the bumblebee]: * \n");
    conn->output = {};

    update_bard_singing();
    QVERIFY(!ch->songs.empty());
    QVERIFY(ch->affected_by_spell(SKILL_SONG_FLIGHT_OF_BEE));
    QVERIFY(IS_AFFECTED(ch, AFF_FLYING));
    QCOMPARE(conn->output, "Your feet feel like air.\n");
    conn->output = {};

    update_bard_singing();
    QVERIFY(ch->songs.empty());
    QVERIFY(ch->affected_by_spell(SKILL_SONG_FLIGHT_OF_BEE));
    QVERIFY(IS_AFFECTED(ch, AFF_FLYING));
    QCOMPARE(conn->output, "");
    conn->output = {};

    affect_update(DC::PULSE_TIME);
    QVERIFY(ch->affected_by_spell(SKILL_SONG_FLIGHT_OF_BEE));
    QVERIFY(IS_AFFECTED(ch, AFF_FLYING));
    QCOMPARE(conn->output, "");
    conn->output = {};

    affect_update(DC::PULSE_TIME);
    QVERIFY(!ch->affected_by_spell(SKILL_SONG_FLIGHT_OF_BEE));
    QVERIFY(!IS_AFFECTED(ch, AFF_FLYING));
    QCOMPARE(conn->output, "Your feet touch the ground once more.\n");
    conn->output = {};

    QCOMPARE(dc.character_list.erase(ch), 1);
    ch->desc = {};
    ch->player = {};
  }

  void test_do_vault_get()
  {
    DC::config cf;
    cf.sql = false;

    DC dc(cf);
    dc.boot_db();
    dc.random_ = QRandomGenerator(0);

    auto ch = new Character(&dc);
    ch->setName(QStringLiteral("Testvault"));
    ch->in_room = 3;
    ch->height = 72;
    ch->weight = 150;
    ch->setClass(CLASS_WARRIOR);
    auto player = new Player;
    ch->player = player;
    ch->setType(Character::Type::Player);
    auto conn = new Connection;
    conn->descriptor = 1;
    conn->character = ch;
    ch->desc = conn;
    dc.character_list.insert(ch);
    ch->do_on_login_stuff();

    auto new_rnum = dc.create_blank_item(1);
    QCOMPARE(new_rnum.error(), create_error::entry_exists);
    vnum_t vnum = 1;
    assert(dc.obj_index.contains(1));
    ObjectPtr o1 = clone_object(vnum);
    ObjectPtr o2 = clone_object(vnum);
    ObjectPtr o3 = clone_object(vnum);
    QVERIFY(o1);
    QVERIFY(o2);
    QVERIFY(o3);
    o1->Name(QStringLiteral("sword"));
    GET_OBJ_SHORT(o1) = str_hsh("a short sword");
    o2->Name(QStringLiteral("sword"));
    GET_OBJ_SHORT(o2) = str_hsh("a short sword");
    o3->Name(QStringLiteral("mushroom"));
    GET_OBJ_SHORT(o3) = str_hsh("a small mushroom");

    o1->obj_flags.extra_flags = ITEM_WARRIOR;
    o2->obj_flags.extra_flags = ITEM_WARRIOR;
    o3->obj_flags.extra_flags = ITEM_ANY_CLASS;

    command_return_t rc;
    rc = do_vault(ch, str_hsh("put all"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You don't feel safe enough to manage your valuables.\n");
    conn->output = {};

    rc = move_char(ch, 3001);
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "");
    conn->output = {};

    vault_data *vault = has_vault(ch->getNameC());
    if (vault)
    {
      remove_vault(ch->getNameC()); // free it up first..
    }

    rc = do_vault(ch, str_hsh("list"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You don't have a vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put all"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You don't have a vault.\n");
    conn->output = {};

    while (ch->getLevel() < 10)
    {
      ch->incrementLevel();
      advance_level(ch, 0);
    }
    QCOMPARE(conn->output, "Your gain is: 11/14 hp, 1/1 m, 1/21 mv, 0/0 prac, 1/1 ki.\nYour gain is: 12/26 hp, 1/2 m, 1/22 mv, 0/0 prac, 0/1 ki.\nYour gain is: 10/36 hp, 1/3 m, 1/23 mv, 0/0 prac, 1/2 ki.\nYour gain is: 14/50 hp, 1/4 m, 1/24 mv, 0/0 prac, 0/2 ki.\nYour gain is: 14/64 hp, 1/5 m, 1/25 mv, 0/0 prac, 1/3 ki.\nYour gain is: 13/77 hp, 1/6 m, 1/26 mv, 0/0 prac, 0/3 ki.\nYou are now able to participate in pkilling!\nRead HELP PKILL for more information.\nYour gain is: 12/89 hp, 1/7 m, 1/27 mv, 0/0 prac, 1/4 ki.\nYour gain is: 11/100 hp, 1/8 m, 1/28 mv, 0/0 prac, 0/4 ki.\nYour gain is: 13/113 hp, 1/9 m, 1/29 mv, 0/0 prac, 1/5 ki.\nYour gain is: 13/126 hp, 1/10 m, 1/30 mv, 0/0 prac, 0/5 ki.\nYou have been given a vault in which to place your valuables!\nRead HELP VAULT for more information.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put all"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "");
    conn->output = {};

    rc = do_vault(ch, str_hsh("list"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "Your vault is currently empty and can hold 100 pounds.\n");
    conn->output = {};

    int status;
    status = obj_to_char(o1, ch);
    QVERIFY(status);
    status = obj_to_char(o2, ch);
    QVERIFY(status);
    status = obj_to_char(o3, ch);
    QVERIFY(status);

    rc = do_vault(ch, str_hsh("put all")); // put all
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "a small mushroom has been placed in the vault.\na short sword has been placed in the vault.\na short sword has been placed in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("list"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "Your vault is at 3 of 100 maximum pounds and contains:\na small mushroom [Excellent] Lvl: 1\n[2] a short sword [Excellent] Lvl: 1\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("list details"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "Your vault is at 3 of 100 maximum pounds and contains:\na small mushroom [Excellent]  Lvl: 1 Wt: 1 HOLD\n[2] a short sword [Excellent] Lvl: 1 Wt: 1 HOLD\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("list testvault details"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "Your vault is at 3 of 100 maximum pounds and contains:\na small mushroom [Excellent]  Lvl: 1 Wt: 1 HOLD\n[2] a short sword [Excellent] Lvl: 1 Wt: 1 HOLD\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("search class warrior"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "\nTestvault:\na small mushroom [Excellent] Lvl: 1\n[2] a short sword [Excellent] Lvl: 1\n\nSearched 1 vaults and found 3 objects.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("search class mage"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "\nTestvault:\na small mushroom [Excellent] Lvl: 1\n\nSearched 1 vaults and found 1 objects.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("search class nobody"));
    QCOMPARE(rc, ReturnValue::eFAILURE);
    conn->output = {};

    rc = do_vault(ch, str_hsh("get all")); // get all
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "a short sword has been removed from the vault.\na short sword has been removed from the vault.\na small mushroom has been removed from the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put all.sword")); // put all.keyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "a short sword has been placed in the vault.\na short sword has been placed in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put mushroom")); // put keyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "a small mushroom has been placed in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("get all.sword")); // get all.keyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "a short sword has been removed from the vault.\na short sword has been removed from the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("get mushroom")); // get keyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "a small mushroom has been removed from the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put 2.mushroom")); // put bad#.keyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You don't have anything like that.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put 1.mushroom")); // put #.keyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "a small mushroom has been placed in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put 2.sword"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "a short sword has been placed in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put 2.sword"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You don't have anything like that.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put 1.sword"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "a short sword has been placed in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("get all.missing")); // get all.missingkeyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "There is nothing like that in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put all.missing")); // put all.missingkeyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put undefined.missing")); // put undefined.missingkeyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You don't have anything like that.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put missing")); // put missing
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You don't have anything like that.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("get missing")); // get missing
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "There is nothing like that in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("get undefined.sword")); // put undefined.keyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "There is nothing like that in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put 1.missing")); // put #.missingkeyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You don't have anything like that.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put 2.missing")); // put bad#.missingkeyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You don't have anything like that.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put -2.sword")); // put invalid#.keyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You don't have anything like that.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put -2.missing")); // put invalid#.missingkeyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You don't have anything like that.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put all"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "");
    conn->output = {};
    rc = do_vault(ch, str_hsh("get undefined.sword")); // get undefined.keyword
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "There is nothing like that in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put all"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "");
    conn->output = {};
    rc = do_vault(ch, str_hsh("get undefined.missing")); // get undefined.missingkeyword
    QCOMPARE(conn->output, "There is nothing like that in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put all"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "");
    conn->output = {};
    rc = do_vault(ch, str_hsh("get 1.sword")); // get #.keyword
    QCOMPARE(conn->output, "a short sword has been removed from the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put all"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "a short sword has been placed in the vault.\n");
    conn->output = {};
    rc = do_vault(ch, str_hsh("get 1.missing")); // get #.missingkeyword
    QCOMPARE(conn->output, "There is nothing like that in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put all"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "");
    conn->output = {};
    rc = do_vault(ch, str_hsh("get 3.sword")); // get bad#.keyword
    QCOMPARE(conn->output, "There is nothing like that in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put all"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "");
    conn->output = {};
    rc = do_vault(ch, str_hsh("get 3.missing")); // get bad#.missingkeyword
    QCOMPARE(conn->output, "There is nothing like that in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put all"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "");
    conn->output = {};
    rc = do_vault(ch, str_hsh("get 3.sword")); // get invalid#.keyword
    QCOMPARE(conn->output, "There is nothing like that in the vault.\n");
    conn->output = {};

    rc = do_vault(ch, str_hsh("put all"));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "");
    conn->output = {};
    rc = do_vault(ch, str_hsh("get 3.missing")); // get invalid#.missingkeyword
    QCOMPARE(conn->output, "There is nothing like that in the vault.\n");
    conn->output = {};

    remove_vault(ch->getNameC());

    QCOMPARE(dc.character_list.erase(ch), 1);
    ch->desc = {};
    ch->player = {};
  }

  void test_fread()
  {
    DC::config cf;
    cf.sql = false;
    DC dc(cf);

    QFile testfile(QStringLiteral("fread_tests.txt"));
    QVERIFY(testfile.open(QIODeviceBase::WriteOnly));
    testfile.write("3\n");
    testfile.write("-1\n");
    testfile.write("abc\n123~\n");
    testfile.write("abc123~\n");
    testfile.write("~\n");
    testfile.write("\n");
    testfile.close();

    FILEPtr stream = dc_fopen(qPrintable(testfile.fileName()), "r");
    QVERIFY(stream);
    QCOMPARE(dc_ftell(stream), 0);

    bool error_range_over_raised = false;
    int val1 = 3333333;
    try
    {
      val1 = fread_int(stream, 0, 0, false);
    }
    catch (error_range_over)
    {
      error_range_over_raised = true;
    }
    QVERIFY(error_range_over_raised);
    QCOMPARE(val1, 3333333);
    QCOMPARE(dc_ftell(stream), 2);

    QCOMPARE(dc_fseek(stream, 0, SEEK_SET), 0);
    bool error_range_under_raised = false;
    val1 = 3333333;
    try
    {
      val1 = fread_int(stream, 10, 20, false);
    }
    catch (error_range_under)
    {
      error_range_under_raised = true;
    }
    QVERIFY(error_range_under_raised);
    QCOMPARE(val1, 3333333);
    QCOMPARE(dc_ftell(stream), 2);

    QCOMPARE(dc_fseek(stream, 0, SEEK_SET), 0);
    int val2 = fread_int(stream, -10, 10);
    QCOMPARE(val2, 3);

    int val3 = fread_int(stream, -10, 10);
    QCOMPARE(val3, -1);

    QString str1 = fread_qstring(stream);
    QCOMPARE(str1, QStringLiteral("abc\n123"));

    QString str2 = fread_qstring(stream);
    QCOMPARE(str2, QStringLiteral("abc123"));

    QString str3 = fread_qstring(stream);
    QCOMPARE(str3, QStringLiteral(""));

    testfile.remove();
  }

  void test_room_write()
  {
    DC::config cf;
    cf.sql = false;

    DC dc(cf);
    dc.boot_db();
    dc.random_ = QRandomGenerator(0);

    QString filename;
    if (!dc.world_file_list.isEmpty())
    {
      filename = dc.world_file_list.first()->filename();
    }
    else
    {
      filename = "1-1.txt";
    }

    QString legacyfile_filename = QStringLiteral("%1.legacyfile").arg(filename);
    QString qfile_filename = QStringLiteral("%1.qfile").arg(filename);
    QString qsavefile_filename = QStringLiteral("%1.qsavefile").arg(filename);
    QString fstream_filename = QStringLiteral("%1.fstream").arg(filename);
    quint64 rooms_written{};
    {
      LegacyFileWorld lfw(QStringLiteral("%1.legacyfile").arg(filename));
      QFile qf(qfile_filename);
      QSaveFile qsf(qsavefile_filename.split('/').last());
      std::fstream fstream_world_file;
      fstream_world_file.open(fstream_filename.toStdString(), std::ios::out);
      QVERIFY(lfw.isOpen());
      QVERIFY(qf.open(QIODeviceBase::WriteOnly));
      QVERIFY(fstream_world_file.is_open());
      QVERIFY(qsf.open(QIODeviceBase::WriteOnly));
      QTextStream out(&qf);
      QTextStream out2(&qsf);

      if (!dc.world_file_list.isEmpty())
      {
        for (const auto &[vnum, enabled] : dc.world_file_list.first()->vnums().asKeyValueRange())
        {
          if (enabled)
          {
            write_one_room(lfw, vnum);
            out << DC::getInstance()->world[vnum];
            out2 << DC::getInstance()->world[vnum];
            fstream_world_file << DC::getInstance()->world[vnum];
            rooms_written++;
          }
        }
      }
      else
      {
        write_one_room(lfw, 1);
        out << DC::getInstance()->world[1];
        out2 << DC::getInstance()->world[1];
        fstream_world_file << DC::getInstance()->world[1];
        rooms_written = 1;
      }

      out << "$~\n";
      out2 << "$~\n";
      // qWarning() << out.status();
      // qWarning() << out2.status();
      QVERIFY(qsf.commit());
      fstream_world_file << "$~\n";
    }

    auto original_checksum = checksumFile(filename);
    auto legacyfile_checksum = checksumFile(legacyfile_filename);
    auto qfile_checksum = checksumFile(qfile_filename);
    auto qsavefile_checksum = checksumFile(qsavefile_filename.split('/').last());
    auto fstream_checksum = checksumFile(fstream_filename);

    QCOMPARE(legacyfile_checksum.toHex(), original_checksum.toHex());
    QCOMPARE(qfile_checksum.toHex(), original_checksum.toHex());
    QCOMPARE(qsavefile_checksum.toHex(), original_checksum.toHex());
    QCOMPARE(fstream_checksum.toHex(), original_checksum.toHex());

    {
      FILEPtr fl = dc_fopen(qPrintable(legacyfile_filename), "r");
      QVERIFY(fl);

      QFile qf(qfile_filename);
      QVERIFY(qf.open(QIODeviceBase::ReadOnly));

      std::fstream fstream_world_file;
      fstream_world_file.open(fstream_filename.toStdString(), std::ios::in);
      QVERIFY(fstream_world_file.is_open());

      QTextStream in(&qf);
      // room_t room_nr = {};

      Room original_room1 = DC::getInstance()->world[1];
      room_t new_room_nr = DC::getInstance()->read_one_room(in, one_new_world_file_item(legacyfile_filename));
      QCOMPARE(new_room_nr, 1);
      Room new_room1 = DC::getInstance()->world[1];
      QCOMPARE(new_room1, original_room1);

      // Room r1;
      // in >> r1;
      // QCOMPARE(r1, original_room1);
      //   fstream_world_file >> r2;
      //   QCOMPARE(r2, original_room1);
    }

    QVERIFY(QFile(legacyfile_filename).remove());
    QVERIFY(QFile(qfile_filename).remove());
    QVERIFY(QFile(qsavefile_filename.split('/').last()).remove());
    QVERIFY(QFile(fstream_filename).remove());
  }

  void test_do_vend()
  {
    DC::config cf;
    cf.sql = false;

    DC dc(cf);
    dc.boot_db();
    dc.random_ = QRandomGenerator(0);
    auto base_character_count = dc.character_list.size();

    auto ch = new Character(&dc);
    ch->setName(QStringLiteral("Testvend"));
    ch->in_room = 3;
    ch->height = 72;
    ch->weight = 150;
    ch->setClass(CLASS_WARRIOR);
    auto player = new Player;
    ch->player = player;
    ch->setType(Character::Type::Player);
    auto conn = new Connection;
    dc.descriptor_list = conn;
    conn->descriptor = 1;
    conn->character = ch;
    ch->desc = conn;
    dc.character_list.insert(ch);
    QCOMPARE(dc.character_list.count(ch), 1);
    QCOMPARE(dc.character_list.size(), base_character_count + 1);
    ch->do_on_login_stuff();
    while (ch->getLevel() < 10)
    {
      ch->incrementLevel();
      advance_level(ch, 0);
    }
    ch->setMove(GET_MAX_MOVE(ch));
    conn->output = {};

    auto ch2 = new Character(&dc);
    ch2->setName(QStringLiteral("Testvend2"));
    ch2->in_room = 3;
    ch2->height = 72;
    ch2->weight = 150;
    ch2->setClass(CLASS_WARRIOR);
    auto player2 = new Player;
    ch2->player = player2;
    ch2->setType(Character::Type::Player);
    auto conn2 = new Connection;
    dc.descriptor_list->next = conn2;
    conn2->descriptor = 1;
    conn2->character = ch2;
    ch2->desc = conn2;
    dc.character_list.insert(ch2);
    QCOMPARE(dc.character_list.size(), base_character_count + 2);
    ch2->do_on_login_stuff();
    while (ch2->getLevel() < 10)
    {
      ch2->incrementLevel();
      advance_level(ch2, 0);
    }
    ch2->setMove(GET_MAX_MOVE(ch2));
    conn2->output = {};

    auto rc = do_channel(ch, str_hsh("auction"));
    QCOMPARE(conn->output, "auction channel turned ON.\n");
    conn->output = {};
    QCOMPARE(rc, ReturnValue::eSUCCESS);

    rc = do_channel(ch2, str_hsh("auction"));
    QCOMPARE(conn2->output, "auction channel turned ON.\n");
    conn2->output = {};
    QCOMPARE(rc, ReturnValue::eSUCCESS);

    rc = ch->do_auction({QStringLiteral("test")});
    QCOMPARE(conn->output, "You auction 'test'\n");
    conn->output = {};
    QCOMPARE(conn2->output, "Testvend auctions 'test'\n");
    conn2->output = {};
    QCOMPARE(rc, ReturnValue::eSUCCESS);

    auto new_mob_rnum = 5258;
    QVERIFY(DC::getInstance()->mob_index.contains(new_mob_rnum));

    auto new_rnum = dc.create_blank_item(1);
    QCOMPARE(new_rnum.error(), create_error::entry_exists);
    int rnum = 1;
    auto o1 = clone_object(rnum);
    auto o2 = clone_object(rnum);
    QVERIFY(o1);
    QVERIFY(o2);
    o1->Name(QStringLiteral("sword"));
    GET_OBJ_SHORT(o1) = str_hsh("a short sword");

    rc = do_vend(ch, str_hsh(""));
    QCOMPARE(conn->output, "You must be in an auction house to do this!\n");
    conn->output = {};
    QCOMPARE(rc, ReturnValue::eFAILURE);

    rc = move_char(ch, 5200);
    QCOMPARE(conn->output, "");
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    rc = move_char(ch2, 5200);
    QCOMPARE(conn->output, "");
    QCOMPARE(rc, ReturnValue::eSUCCESS);

    auto items_posted_qty = dc.TheAuctionHouse.getItemsPosted();

    rc = do_vend(ch, str_hsh(""));
    QCOMPARE(conn->output, "Syntax: vend <buy | sell | list | cancel | modify | collect | search | identify>\n");
    conn->output = {};
    QCOMPARE(rc, ReturnValue::eSUCCESS);

    rc = do_vend(ch, str_hsh("sell sword"));
    QCOMPARE(conn->output, "You don't seem to have that item.\nSyntax: vend sell <item> <price> [person]\n");
    conn->output = {};
    QCOMPARE(rc, ReturnValue::eSUCCESS);

    auto status = obj_to_char(o1, ch);
    QVERIFY(status);

    rc = do_vend(ch, str_hsh("sell sword"));
    QCOMPARE(conn->output, "How much do you want to sell it for?\nSyntax: vend sell <item> <price> [person]\n");
    conn->output = {};
    QCOMPARE(rc, ReturnValue::eSUCCESS);

    rc = do_vend(ch, str_hsh("sell sword 1000"));
    QCOMPARE(conn->output, "The Consignment broker informs you that he does not handle items that have been restrung.\n");
    conn->output = {};
    QCOMPARE(rc, ReturnValue::eSUCCESS);

    extract_obj(o1);

    status = obj_to_char(o2, ch);
    QVERIFY(status);

    QCOMPARE(conn2->output, "");
    rc = do_vend(ch, str_hsh("sell item 1000000"));
    QCOMPARE(conn->output, "You are now selling a reflecty test item for 1000000 coins.\n"
                           "The Consignment Broker auctions 'Testvend is selling \"a reflecty test item\" for 1000000 gold.'\n"
                           "Saving Testvend.\n");
    conn->output = {};
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn2->output, "The Consignment Broker auctions 'Testvend is selling \"a reflecty test item\" for 1000000 gold.'\n");

    rc = do_vend(ch, str_hsh("list mine"));
    QCOMPARE(conn->output, "Ticket-Buyer--------Price------Status--T--Item---------------------------\n\n"
                           "You are using 1 of your 1 available tickets.\n\n"
                           "00002)              1,000,000  PUBLIC     a reflecty test item          \n\n"
                           "'N' indicates an item is NO_TRADE and requires a Genuine Wendy Wingding to purchase.\n"
                           "'*' indicates you are unable to use this item.\n");
    conn->output = {};
    QCOMPARE(rc, ReturnValue::eSUCCESS);

    rc = do_vend(ch, str_hsh("cancel 2"));
    QCOMPARE(conn->output, "The Consignment Broker retrieves a reflecty test item and returns it to you.\nSaving Testvend.\n");
    conn->output = {};
    QCOMPARE(rc, ReturnValue::eSUCCESS);

    rc = do_vend(ch, str_hsh("list mine"));
    QCOMPARE(conn->output, "Ticket-Buyer--------Price------Status--T--Item---------------------------\n\n"
                           "You do not have any tickets.\n\n"
                           "You are using 0 of your 1 available tickets.\n");
    conn->output = {};
    QCOMPARE(rc, ReturnValue::eSUCCESS);

    dc.TheAuctionHouse.setItemsPosted(items_posted_qty);
    dc.TheAuctionHouse.Save();

    QCOMPARE(dc.character_list.erase(ch), 1);
    QCOMPARE(dc.character_list.count(ch), 0);
    QCOMPARE(dc.character_list.erase(ch2), 1);
    QCOMPARE(dc.character_list.count(ch2), 0);
    ch->desc = {};
    ch->player = {};
    ch2->desc = {};
    ch2->player = {};
  }

  void test_do_medit()
  {
    DC::config cf;
    cf.sql = false;

    DC dc(cf);
    dc.boot_db();
    dc.random_ = QRandomGenerator(0);
    auto base_character_count = dc.character_list.size();

    auto ch = new Character(&dc);
    assert(ch);
    ch->in_room = 3;
    ch->setName(QStringLiteral("Test"));
    auto player = new Player;
    assert(player);
    ch->player = player;
    ch->setType(Character::Type::Player);
    auto conn = new Connection;
    dc.descriptor_list = conn;
    conn->descriptor = 1;
    conn->character = ch;
    ch->desc = conn;
    dc.character_list.insert(ch);
    conn->output = {};

    auto rc = do_medit(ch, str_hsh(""));
    QCOMPARE(conn->output, "Syntax:  medit [mob_num] [field] [arg]\n  Edit a mob_num with no field or arg to view the item.\n  Edit a field with no args for help on that field.\n\nThe field must be one of the following:\n          keywords         shortdesc          longdesc       description\n               sex             class              race             level\n         alignment      loadposition   defaultposition          actflags\n       affectflags        numdamdice       sizedamdice           damroll\n           hitroll       hphitpoints              gold  experiencepoints\n            immune           suscept            resist        armorclass\n              stat          strength         dexterity      intelligence\n            wisdom      constitution               new            delete\n              type                v1                v2                v3\n                v4\n");
    conn->output = {};
    ch->player->last_mob_edit = {};
    QCOMPARE(rc, ReturnValue::eFAILURE);

    rc = do_medit(ch, str_hsh("0"));
    QCOMPARE(conn->output, "0 is an invalid mob vnum.\n");
    conn->output = {};
    ch->player->last_mob_edit = {};
    QCOMPARE(rc, ReturnValue::eFAILURE);

    rc = do_medit(ch, str_hsh("-1"));
    QCOMPARE(conn->output, "-1 is an invalid mob vnum.\n");
    conn->output = {};
    ch->player->last_mob_edit = {};
    QCOMPARE(rc, ReturnValue::eFAILURE);

    rc = do_medit(ch, str_hsh("1"));
    QCOMPARE(conn->output, "Changing last mob vnum from 0 to 1.\nMOB - Name: [chain]  VNum: 1  QTY: 1  In room: -1 Mobile type: NORMAL\nShort description: Chain\nTitle: None\nLong description: Chain is here, looking for ideas to steal.\nDetailed description:\nKevin looks like he's between the ages of 22-24.  He is picking his nose.\nEvery few seconds he types \"score\" then he jots down some notes.  He\nappears to be reading as many help files as he can find.  He also seems\ninterested in finding a copy of the DC code, and is keeping an eye out for\nany Imps that might be nearby.\n\nClass: Mage   Level:[105] Alignment:[0] Spelldamage:[30] Race: Rodent\nMobspec: exists  Progtypes: 25611\nHeight:[198]  Weight:[200]  Sex:[FEMALE]  Hometown:[3001]\nStr:[15]+[ 0]=15 Int:[15]+[ 0]=15 Wis:[10]+[ 0]=10\nDex:[20]+[ 0]=20 Con:[20]+[ 0]=20\nMana:[ 1150/ 1150+27  ]  Hit:[ 4000/ 4000+166]  Move:[ 1150/ 1150+105]  Ki:[175/175]\nAC:[-40]  Exp:[0]  Hitroll:[21]  Damroll:[33]  Gold: [0]\nPosition: Standing  Fighting: Nobody  Default position: Standing  Timer:[0] \nNPC flags: [134217731 0]SPEC SENTINEL NOMATRIX \nNon-Combat Special Proc: exists  Combat Special Proc: none  Mob Progs: exists\nNPC Bare Hand Damage: 0d0.\nCarried weight: 0   Carried items: 0\nItems in inventory: 0  Items in equipment: 0\nSave Vs: FIRE[35] COLD[35] ENERGY[35] ACID[35] MAGIC[35] POISON[-15]\nThirst: -1  Hunger: -1  Drunk: -1\nMelee: [0] Spell: [0] Song: [0] Reflect: [0]\nTracking: 'NOBODY'\nHates: 'NOBODY'\nFears: 'NOBODY'\nMaster: 'NOBODY'\nFollowers:\nCombat flags: NoBits \nAffected by: [35914280 0] DETECT-INVISIBLE SENSE-LIFE EAS true-SIGHT INFARED \nImmune: [3669751] PIERCE SLASH MAGIC FIRE ENERGY ACID POISON COLD PARA BLUDGEON WHIP CRUSH HIT BITE STING CLAW PHYSICAL KI SONG \nSusceptible: [128] POISON \nResistant: [0] NoBits \nLag Left:  0\n");
    conn->output = {};
    ch->player->last_mob_edit = {};
    QCOMPARE(rc, ReturnValue::eSUCCESS);

    rc = do_medit(ch, str_hsh("abc"));
    QCOMPARE(conn->output, "Syntax:  medit [mob_num] [field] [arg]\n"
                           "  Edit a mob_num with no field or arg to view the item.\n"
                           "  Edit a field with no args for help on that field.\n\n"
                           "The field must be one of the following:\n"
                           "          keywords         shortdesc          longdesc       description\n"
                           "               sex             class              race             level\n"
                           "         alignment      loadposition   defaultposition          actflags\n"
                           "       affectflags        numdamdice       sizedamdice           damroll\n"
                           "           hitroll       hphitpoints              gold  experiencepoints\n"
                           "            immune           suscept            resist        armorclass\n"
                           "              stat          strength         dexterity      intelligence\n"
                           "            wisdom      constitution               new            delete\n"
                           "              type                v1                v2                v3\n"
                           "                v4\n");
    conn->output = {};
    ch->player->last_mob_edit = {};
    QCOMPARE(rc, ReturnValue::eFAILURE);
  }

  void do_test_shop()
  {
    DC::config cf;
    cf.sql = false;

    DC dc(cf);
    dc.boot_db();
    dc.random_ = QRandomGenerator(0);
    auto base_character_count = dc.character_list.size();

    auto ch = new Character(&dc);
    ch->setName(QStringLiteral("Test"));
    ch->setPosition(position_t::STANDING);
    auto player = new Player;
    ch->player = player;
    ch->setType(Character::Type::Player);
    auto conn = new Connection;
    dc.descriptor_list = conn;
    conn->descriptor = 1;
    conn->character = ch;
    ch->desc = conn;
    dc.character_list.insert(ch);
    conn->output = {};

    auto rc = move_char(ch, 3009);
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "");
    QCOMPARE(ch->in_room, 3009);
    ch->setPosition(position_t::STANDING);

    rc = do_look(ch, str_hsh(""));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    auto expected = "Sadus' House of Fish and Pastries\n"
                    "   You are standing inside a small bakery, filled with the aromatic smells of\n"
                    "baking bread and sweet rolls.  Pastries and cakes are arranged behind a large\n"
                    "glass walled counter.  A rack along the east wall holds an assortment of smoked\n"
                    "fish and frozen pizzas.  A small sign sits on the counter, next to the large\n"
                    "brass-keyed cash register, which gleams beneath its dusting of flour.\n"
                    "Bob Baker is here, wiping flour from his face with one hand.\n"
                    "-Bob Baker has: aura! flying!\n"
                    "Exits: south \n"_ba;

    // Debug code usable for finding exact character difference
    //
    // qDebug("%lld vs %lld", conn->output.size(), expected.size());
    //
    // for (auto i = 0LL; i < conn->output.size(); i++)
    // {
    //   if (conn->output[i] != expected[i])
    //   {
    //     qDebug("%lld different (%d)vs(%d)", i, conn->output[i], expected[i]);
    //     break;
    //   }
    // }

    QCOMPARE(conn->output, expected);
    conn->output = {};

    QCOMPARE(ch->command_interpreter("list"), ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "[Amt] [ Price ] [ VNUM ] Item\n"
                           "[  1] [     55] [  3011] a delicious DONUT.\n"
                           "[  1] [    165] [  3010] a chewy salted fish.\n"
                           "[  1] [    110] [  3009] a zesty tombstone pizza.\n"
                           "[  1] [     82] [  3008] a slice of cherry pie.\n"
                           "Type 'identify vVNUM' for details about a specific object. Example: identify v3011\n");
    conn->output = {};
  }
  void test_getObjectVNUM()
  {
    DC::config cf;
    cf.sql = false;

    DC dc(cf);
    dc.boot_db();

    auto obj = DC::getInstance()->obj_index[1].item;
    QCOMPARE(DC::getInstance()->getObjectVNUM(obj), DC::getInstance()->obj_index[1].vnum());

    bool ok = false;
    DC::getInstance()->getObjectVNUM(obj, &ok);
    QCOMPARE(ok, true);
    ok = false;
    QCOMPARE(DC::getInstance()->getObjectVNUM(obj, nullptr), DC::getInstance()->obj_index[1].vnum());
  }
  void test_barbarian_guild_lever()
  {
    DC::config cf;
    cf.sql = false;

    DC dc(cf);
    dc.boot_db();

    auto ch = new Character(&dc);
    ch->setName(QStringLiteral("Testpuller"));
    ch->setClass(CLASS_BARBARIAN);
    ch->player = new Player;
    ch->setType(Character::Type::Player);
    ch->setLevel(10);
    ch->desc = new Connection;
    ch->desc->descriptor = 1;
    ch->desc->character = ch;
    dc.character_list.insert(ch);
    ch->do_on_login_stuff();
    char_to_room(ch, 1928);

    const auto zone = dc.world[1928].zone;
    auto &north = dc.world[1928].dir_option[NORTH]->exit_info;
    auto &south = dc.world[1931].dir_option[SOUTH]->exit_info;
    dc.resetZone(zone);
    QVERIFY(isSet(north, EX_LOCKED));
    QVERIFY(isSet(north, EX_CLOSED));
    QVERIFY(isSet(south, EX_CLOSED));

    QCOMPARE(ch->command_interpreter("pull tusk"), ReturnValue::eSUCCESS);
    QVERIFY(!isSet(north, EX_LOCKED));
    QVERIFY(!isSet(north, EX_CLOSED));
    QVERIFY(!isSet(south, EX_CLOSED));

    // the zone reset shuts it again
    dc.resetZone(zone);
    QVERIFY(isSet(north, EX_LOCKED));
    QVERIFY(isSet(north, EX_CLOSED));
    QVERIFY(isSet(south, EX_CLOSED));
  }

  void test_mob_count_after_extract()
  {
    DC::config cf;
    cf.sql = false;

    DC dc(cf);
    dc.boot_db();

    const vnum_t vnum = 3081;
    QVERIFY(dc.mob_index.contains(vnum));
    const auto start = countMobsInWorld(vnum);

    auto first = dc.clone_mobile(vnum);
    auto second = dc.clone_mobile(vnum);
    char_to_room(first, 3014);
    char_to_room(second, 3014);
    QCOMPARE(countMobsInWorld(vnum), start + 2);

    extract_char(first, true);
    QCOMPARE(countMobsInWorld(vnum), start + 1);
    dc.removeDead();
    QCOMPARE(countMobsInWorld(vnum), start + 1);
  }
  void test_mob_only_target_prefix()
  {
    DC::config cf;
    cf.sql = false;

    DC dc(cf);
    dc.boot_db();

    auto newPlayer = [&dc](QString name)
    {
      auto ch = new Character(&dc);
      ch->setName(name);
      ch->setClass(CLASS_WARRIOR);
      ch->player = new Player;
      ch->setType(Character::Type::Player);
      ch->setLevel(10);
      ch->desc = new Connection;
      ch->desc->descriptor = 1;
      ch->desc->character = ch;
      dc.character_list.insert(ch);
      ch->do_on_login_stuff();
      char_to_room(ch, 3001);
      return ch;
    };
    auto ch = newPlayer(QStringLiteral("Testlooker"));
    auto player = newPlayer(QStringLiteral("Shadow"));
    auto mob = dc.clone_mobile(3081);
    QVERIFY(mob);
    mob->setName(QStringLiteral("shadow"));
    char_to_room(mob, 3001);

    QCOMPARE(ch->get_char_room_vis(QStringLiteral("shadow")), mob);
    QCOMPARE(ch->get_char_room_vis(QStringLiteral("m.shadow")), mob);
    QCOMPARE(ch->get_char_room_vis(QStringLiteral("M.shad")), mob);
    QCOMPARE(ch->get_char_room_vis(QStringLiteral("0.shadow")), player);
    QVERIFY(!ch->get_char_room_vis(QStringLiteral("m.testlooker")));
    QVERIFY(!ch->get_char_room_vis(QStringLiteral("x.shadow")));

    char_from_room(player);
    char_to_room(player, 3001);
    QCOMPARE(ch->get_char_room_vis(QStringLiteral("shadow")), player);
    QCOMPARE(ch->get_char_room_vis(QStringLiteral("m.shadow")), mob);
    QCOMPARE(ch->get_char_room_vis(QStringLiteral("0.shadow")), player);
  }
  void test_do_consent()
  {
    DC::config cf;
    cf.sql = false;

    DC dc(cf);
    dc.boot_db();

    auto newPlayer = [&dc](QString name)
    {
      auto ch = new Character(&dc);
      ch->setName(name);
      ch->setClass(CLASS_WARRIOR);
      ch->player = new Player;
      ch->setType(Character::Type::Player);
      ch->setLevel(10);
      ch->desc = new Connection;
      ch->desc->descriptor = 1;
      ch->desc->character = ch;
      dc.character_list.insert(ch);
      ch->do_on_login_stuff();
      char_to_room(ch, 3001);
      return ch;
    };
    auto owner = newPlayer(QStringLiteral("Testowner"));
    auto looter = newPlayer(QStringLiteral("Testlooter"));
    QVERIFY(looter);

    auto corpse = clone_object(1);
    QVERIFY(corpse);
    corpse->Name(QStringLiteral("corpse Testowner pc"));
    corpse->obj_flags.type_flag = ITEM_CONTAINER;
    corpse->obj_flags.value[3] = 1;

    QCOMPARE(do_consent(owner, "testlooter"), ReturnValue::eSUCCESS);
    QCOMPARE(corpse->Name(), QStringLiteral("corpse Testowner pc testlooter_consent"));
    QVERIFY(isexact(QStringLiteral("Testlooter_consent"), corpse->Name()));

    // a second consent for the same player changes nothing
    QCOMPARE(do_consent(owner, "testlooter"), ReturnValue::eSUCCESS);
    QCOMPARE(corpse->Name(), QStringLiteral("corpse Testowner pc testlooter_consent"));
  }

  void test_blackjack()
  {
    DC::config cf;
    cf.sql = false;
    DC dc(cf);
    dc.boot_db();
    dc.random_ = QRandomGenerator(0);
    auto base_character_count = dc.character_list.size();

    auto ch = new Character(&dc);
    ch->setName(QStringLiteral("Test"));
    ch->setPosition(position_t::STANDING);
    auto player = new Player;
    ch->player = player;
    ch->setType(Character::Type::Player);
    auto conn = new Connection;
    dc.descriptor_list = conn;
    conn->descriptor = 1;
    conn->character = ch;
    ch->desc = conn;
    dc.character_list.insert(ch);
    conn->output = {};

    auto rc = move_char(ch, 21905);
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "");
    QCOMPARE(ch->in_room, 21905);
    ch->setPosition(position_t::STANDING);

    rc = do_look(ch, str_hsh(""));
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "The Platinum Club blackjack tables\n"
                           "   People scurry about the blackjack area, searching for perhaps a lively\n"
                           "table, the bar, or possibly the ATM machine.  A cocktail waitress in a short\n"
                           "skirt rushes by, a tray of drinks on one hand.\n"
                           "A table covered in deep purple felt stands here.\n"
                           "A blackjack dealer stands here, smiling and waiting for the patrons.\n"
                           "-the blackjack dealer has: aura! \n"
                           "Exits: south \n");
    conn->output = {};

    QCOMPARE(ch->command_interpreter("list"), ReturnValue::eFAILURE);
    QCOMPARE(conn->output, "Sorry, but you cannot do that here!\n"
                           "\x1B[1m\x1B[0m\x1B[37m");
    conn->output = {};

    rc = ch->command_interpreter("look table");
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "@---------------------------------@\n"
                           "|    Platinum Towers Blackjack    |\n"
                           "|                                 |\n"
                           "|      Min Bet: 5 platinum        |\n"
                           "|     Max Bet: 250 platinum       |\n"
                           "|                                 |\n"
                           "@---------------------------------@\n"
                           "Enter \"help CASINO\" for more information\nor BET <amount> to place a bet.\n"
                           "\x1B[1m\x1B[0m\x1B[37m");
    conn->output = {};

    rc = ch->command_interpreter("bet abc");
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "The dealer shuffles the deck.\n"
                           "Bet how much?\n"
                           "Syntax: bet <amount>\n");
    conn->output = {};

    rc = ch->command_interpreter("bet 0");
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "Minimum bet: 5\n"
                           "Maximum bet: 250\n");
    conn->output = {};

    rc = ch->command_interpreter("bet -1");
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "Minimum bet: 5\n"
                           "Maximum bet: 250\n");
    conn->output = {};

    rc = ch->command_interpreter("bet 100000");
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "Minimum bet: 5\n"
                           "Maximum bet: 250\n");
    conn->output = {};

    rc = ch->command_interpreter("bet 250");
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You cannot afford that.\n");
    conn->output = {};

    ch->plat = 5;
    rc = ch->command_interpreter("bet 5");
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "The dealer accepts your bet.\n");
    conn->output = {};

    check_timer();
    QCOMPARE(conn->output, "");
    conn->output = {};

    check_timer();
    QCOMPARE(conn->output, "The dealer says 'No more bets!'\n"
                           "\n"
                           "The dealer passes out cards to everyone at the table.\n"
                           "The dealer says 'It's your turn, Test, what would you like to do?'\n");
    conn->output = {};

    ch->do_toggle({"ansi"});
    QVERIFY(isSet(ch->player->toggles, Player::PLR_ANSI));
    QCOMPARE(conn->output, "ANSI COLOR on.\n");
    conn->output = {};

    REMOVE_BIT(ch->player->toggles, Player::PLR_ASCII);
    conn->setOutput(ch->createBlackjackPrompt());
    QCOMPARE(conn->output, "You can: \x1B[1m\x1B[36mHIT STAY DOUBLE \x1B[0m\x1B[37m\n"
                           "\n"
                           "\x1B[1m\x1B[32mTest\x1B[0m\x1B[37m:  \x1B[1m\x1B[31m5h\x1B[0m\x1B[37m \x1B[1m\x1B[30m3s\x1B[0m\x1B[37m = 8   \x1B[1m\x1B[33mDealer\x1B[0m\x1B[37m:  \x1B[1m\x1B[31m6h\x1B[0m\x1B[37m \x1B[1mDC\x1B[0m\x1B[37m\n");
    conn->output = {};

    SET_BIT(ch->player->toggles, Player::PLR_ASCII);
    conn->setOutput(ch->createBlackjackPrompt());
    QCOMPARE(conn->output, "You can: \x1B[1m\x1B[36mHIT STAY DOUBLE \x1B[0m\x1B[37m\n"
                           "\n"
                           "      \x1B[1m,---,\x1B[0m\x1B[37m\x1B[1m,---,\x1B[0m\x1B[37m               \x1B[1m,---,\x1B[0m\x1B[37m\x1B[1m,---,\x1B[0m\x1B[37m\n"
                           "\x1B[1m\x1B[32mTest\x1B[0m\x1B[37m: \x1B[1m|\x1B[0m\x1B[37m \x1B[1m\x1B[31m5\x1B[0m\x1B[37m \x1B[1m|\x1B[0m\x1B[37m\x1B[1m|\x1B[0m\x1B[37m \x1B[1m\x1B[30m3\x1B[0m\x1B[37m \x1B[1m|\x1B[0m\x1B[37m = 8   \x1B[1m\x1B[33mDealer\x1B[0m\x1B[37m: \x1B[1m|\x1B[0m\x1B[37m \x1B[1m\x1B[31m6\x1B[0m\x1B[37m \x1B[1m|\x1B[0m\x1B[37m\x1B[1m| D |\x1B[0m\x1B[37m\n"
                           "      \x1B[1m|\x1B[0m\x1B[37m \x1B[1m\x1B[31mh\x1B[0m\x1B[37m \x1B[1m|\x1B[0m\x1B[37m\x1B[1m|\x1B[0m\x1B[37m \x1B[1m\x1B[30ms\x1B[0m\x1B[37m \x1B[1m|\x1B[0m\x1B[37m               \x1B[1m|\x1B[0m\x1B[37m \x1B[1m\x1B[31mh\x1B[0m\x1B[37m \x1B[1m|\x1B[0m\x1B[37m\x1B[1m| C |\x1B[0m\x1B[37m\n"
                           "      \x1B[1m'---'\x1B[0m\x1B[37m\x1B[1m'---'\x1B[0m\x1B[37m               \x1B[1m'---'\x1B[0m\x1B[37m\x1B[1m'---'\x1B[0m\x1B[37m\n");
    conn->output = {};

    ch->do_toggle({"ansi"});
    QVERIFY(!isSet(ch->player->toggles, Player::PLR_ANSI));
    QCOMPARE(conn->output, "ANSI COLOR \x1B[1m\x1B[31moff\x1B[0m\x1B[37m.\n");
    conn->output = {};

    REMOVE_BIT(ch->player->toggles, Player::PLR_ASCII);
    conn->setOutput(ch->createBlackjackPrompt());
    QCOMPARE(conn->output, "You can: HIT STAY DOUBLE \n"
                           "\n"
                           "Test:  5h 3s = 8   Dealer:  6h DC\n");
    conn->output = {};

    SET_BIT(ch->player->toggles, Player::PLR_ASCII);
    conn->setOutput(ch->createBlackjackPrompt());
    QCOMPARE(conn->output, "You can: HIT STAY DOUBLE \n"
                           "\n"
                           "      ,---,,---,               ,---,,---,\n"
                           "Test: | 5 || 3 | = 8   Dealer: | 6 || D |\n"
                           "      | h || s |               | h || C |\n"
                           "      '---''---'               '---''---'\n");
    conn->output = {};

    QCOMPARE(ch->command_interpreter("hit"), ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You hit and receive a Qc.\n"
                           "The dealer says 'It's your turn, Test, what would you like to do?'\n");
    conn->output = {};
    REMOVE_BIT(ch->player->toggles, Player::PLR_ASCII);
    conn->setOutput(ch->createBlackjackPrompt());
    QCOMPARE(conn->output, "You can: HIT STAY \n"
                           "\n"
                           "Test:  5h 3s Qc = 18   Dealer:  6h DC\n");
    conn->output = {};

    QCOMPARE(ch->command_interpreter("hit"), ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You hit and receive a 5d.\n"
                           "You BUSTED!\n"
                           "The dealer takes your bet.\n");
    conn->output = {};

    check_timer();
    QCOMPARE(conn->output, "");
    conn->output = {};
    check_timer();
    QCOMPARE(conn->output, "It is now the dealer's turn.\n"
                           "The dealer flips over his card revealing a \x1B[1m\x1B[31mAd\x1B[0m\x1B[37m.\n"
                           "The dealer has 17!\n");
    conn->output = {};
    check_timer();
    QCOMPARE(conn->output, "The dealer says 'Place your bets!'\n");
    conn->output = {};

    ch->plat = 5;
    rc = ch->command_interpreter("bet 5");
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "The dealer accepts your bet.\n");
    conn->output = {};

    check_timer();
    QCOMPARE(conn->output, "");
    conn->output = {};

    check_timer();
    QCOMPARE(conn->output, "The dealer says 'No more bets!'\n"
                           "\n"
                           "The dealer passes out cards to everyone at the table.\n"
                           "The dealer says 'It's your turn, Test, what would you like to do?'\n");
    conn->output = {};

    REMOVE_BIT(ch->player->toggles, Player::PLR_ASCII);
    conn->setOutput(ch->createBlackjackPrompt());
    QCOMPARE(conn->output, "You can: HIT STAY DOUBLE \n"
                           "\n"
                           "Test:  7d Jh = 17   Dealer:  Qs DC\n");
    conn->output = {};

    QCOMPARE(ch->command_interpreter("stay"), ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "Test stays.\n");
    conn->output = {};

    check_timer();
    QCOMPARE(conn->output, "");
    conn->output = {};

    check_timer();
    QCOMPARE(conn->output, "It is now the dealer's turn.\n"
                           "The dealer flips over his card revealing a \x1B[1m\x1B[30m8s\x1B[0m\x1B[37m.\n"
                           "The dealer has 18!\n"
                           "You LOSE your bet!\n");
    conn->output = {};

    check_timer();
    QCOMPARE(conn->output, "The dealer says 'Place your bets!'\n");
    conn->output = {};

    ch->plat = 5;
    rc = ch->command_interpreter("bet 5");
    QCOMPARE(rc, ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "The dealer accepts your bet.\n");
    conn->output = {};

    check_timer();
    QCOMPARE(conn->output, "");
    conn->output = {};

    check_timer();
    QCOMPARE(conn->output, "The dealer says 'No more bets!'\n"
                           "\n"
                           "The dealer passes out cards to everyone at the table.\n"
                           "The dealer says 'Blackjack insurance is available. Type INSURANCE to buy some.'\n");
    conn->output = {};

    REMOVE_BIT(ch->player->toggles, Player::PLR_ASCII);
    conn->setOutput(ch->createBlackjackPrompt());
    QCOMPARE(conn->output, "You can: INSURANCE \n"
                           "\n"
                           "Test:  Qd 4s = 14   Dealer:  As DC\n");
    conn->output = {};

    QCOMPARE(ch->command_interpreter("insurance"), ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You cannot afford an insurance bet right now.\n");
    conn->output = {};

    ch->plat = 5;
    QCOMPARE(ch->command_interpreter("insurance"), ReturnValue::eSUCCESS);
    QCOMPARE(conn->output, "You make an insurance bet.\n");
    conn->output = {};

    REMOVE_BIT(ch->player->toggles, Player::PLR_ASCII);
    conn->setOutput(ch->createBlackjackPrompt());
    QCOMPARE(conn->output, "\nTest:  Qd 4s = 14   Dealer:  As DC\n");
    conn->output = {};

    check_timer();
    QCOMPARE(conn->output, "");
    conn->output = {};

    check_timer();
    QCOMPARE(conn->output, "");
    conn->output = {};
  }

  void test_sustain()
  {
    QCOMPARE(sustain_interval(1), 30);
    QCOMPARE(sustain_interval(50), 18);
    QCOMPARE(sustain_interval(100), 5);

    DC::config cf;
    cf.sql = false;
    DC dc(cf);
    auto ch = new Character(&dc);
    ch->player = new Player;
    ch->setType(Character::Type::Player);
    ch->max_mana = 1000;
    QCOMPARE(mana_limit(ch), 1000);

    ch->player->config = new PlayerConfig;
    ch->player->config->insert("sustain", u"%1,%2"_s.arg(SPELL_ARMOR).arg(SPELL_FLY));
    QCOMPARE(sustained_spells(ch), (QList<int>{SPELL_ARMOR, SPELL_FLY}));

    auto reserve = SUSTAIN_RESERVE_MULTIPLIER * (use_mana(ch, SPELL_ARMOR) + use_mana(ch, SPELL_FLY));
    QCOMPARE(sustain_reserve(ch), reserve);
    QCOMPARE(mana_limit(ch), 1000 - reserve);

    ch->max_mana = 1;
    QCOMPARE(mana_limit(ch), 0);
  }

  void test_legacy_prompts()
  {
    DC::config cf;
    cf.sql = false;
    DC dc(cf);
    dc.boot_db();
    dc.random_ = QRandomGenerator(0);
    auto base_character_count = dc.character_list.size();

    auto p1 = new Character(&dc), g1 = new Character(&dc), g2 = new Character(&dc), g3 = new Character(&dc), g4 = new Character(&dc);

    auto count = 0;
    QStringList names = {QStringLiteral("Agis"), QStringLiteral("Thalanil"), QStringLiteral("Elluin"), QStringLiteral("Dakath"), QStringLiteral("Reptar")};
    for (CharacterPtr ch : {p1, g1, g2, g3, g4})
    {
      ch->setName(names.value(count++));
      ch->plat = 1111;
      ch->setGold(40000);
      ch->player = new Player;
      ch->setType(Character::Type::Player);
      ch->setPosition(position_t::STANDING);
      GET_TITLE(ch) = str_dup("the great");
      ch->alignment = 123;
      // divide by zero error if max values are 0
      ch->ki = 1230;
      ch->max_ki = 1234;
      ch->hit = 2340;
      ch->max_hit = 2345;
      ch->mana = 3450;
      ch->max_mana = 3456;
      ch->setMove(4560);
      ch->max_move = 4567;
      ch->player->last_obj_vnum = 2222;
      ch->player->last_mob_edit = 4444;

      ch->desc = new Connection;
      ch->desc->descriptor = 1;
      ch->desc->character = ch;
      ch->desc->output = {};

      if (dc.descriptor_list)
        ch->desc->next = dc.descriptor_list;
      dc.descriptor_list = ch->desc;
      dc.character_list.insert(ch);

      QCOMPARE(move_char(ch, 3014), ReturnValue::eSUCCESS);
      QCOMPARE(ch->desc->output, "");
    }

    QCOMPARE(do_found(p1, "."), ReturnValue::eSUCCESS);
    QCOMPARE(p1->desc->output, "You found: .\n");
    p1->desc->output = {};

    QCOMPARE(do_look(p1, ""), ReturnValue::eSUCCESS);
    p1->desc->output = {};

    for (CharacterPtr ch : {g1, g2, g3, g4})
    {
      ch->desc->output = {};
      p1->desc->output = {};
      QCOMPARE(do_follow(ch, str_hsh(qUtf8Printable(names[0]))), ReturnValue::eSUCCESS);
      QCOMPARE(ch->desc->output, "You now follow Agis.\n");
      QCOMPARE(p1->desc->output, QStringLiteral("%1 starts following you.\n").arg(ch->getName().replace(0, 1, ch->getName()[0].toUpper())));
      ch->desc->output = {};
      p1->desc->output = {};
      QCOMPARE(do_group(p1, str_hsh(qUtf8Printable(ch->getName()))), ReturnValue::eSUCCESS);
      QCOMPARE(p1->desc->output, QStringLiteral("%1 is now a group member.\n").arg(ch->getName().replace(0, 1, ch->getName()[0].toUpper())));
      p1->desc->output = {};
    }

    QList<QChar> prompt_variables;
    for (char c = ' '; c <= '~'; ++c)
      prompt_variables.append(c);

    QMap<QString, QString> parsed_prompt_variables;
    weather_info.sky = SKY_CLOUDLESS;
    weather_info.sunlight = 0;
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%y"), " ");
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("% "), "% ");    // %
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%!"), "%! ");   // %!
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%\""), "%\" "); // %"
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%#"), "%# ");   // %#
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%$"), "1111 "); // %$
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%%"), "% ");    // %%
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%&"), "%& ");   // %&
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%'"), "%' ");   // %'
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%("), "%( ");   // %(
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%)"), "%) ");   // %)
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%*"), "%* ");   // %*
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%+"), "%+ ");   // %+
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%,"), "%, ");   // %,
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%-"), "%- ");   // %-
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%."), "%. ");   // %.
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%/"), "%/ ");   // %/

    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%0"), " ");   // %0
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%1"), " ");   // %1
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%2"), " ");   // %2
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%3"), " ");   // %3
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%4"), " ");   // %4
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%5"), " ");   // %5
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%6"), " ");   // %6
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%7"), " ");   // %7
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%8"), " ");   // %8
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%9"), "%9 "); // %9
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%:"), "%: "); // %:
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%;"), "%; "); // %;
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%<"), "%< "); // %<
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%="), "%= "); // %=
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%>"), "%> "); // %>
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%?"), "%? "); // %?
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%@"), "%@ "); // %@

    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%A"), "123 ");  // %A
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%B"), "2340 "); // %B
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%F"), " ");     // %F

    QCOMPARE(p1->do_toggle({"ansi"}), ReturnValue::eSUCCESS);
    p1->desc->output = {};
    QVERIFY(isSet(p1->player->toggles, Player::PLR_ANSI));
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%E"), "\u001B[32m2340\u001B[0m\u001B[37m ");         // %E
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%A"), "\u001B[1m\u001B[37m123\u001B[0m\u001B[37m "); // %A
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%B"), "\u001B[32m2340\u001B[0m\u001B[37m ");         // %B
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%0"), "\u001B[0m\u001B[37m ");                       // %0
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%1"), "\u001B[31m ");                                // %1
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%2"), "\u001B[32m ");                                // %2
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%3"), "\u001B[33m ");                                // %3
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%4"), "\u001B[34m ");                                // %4
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%5"), "\u001B[35m ");                                // %5
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%6"), "\u001B[36m ");                                // %6
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%7"), "\u001B[37m ");                                // %7
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%8"), "\u001B[1m ");                                 // %8

    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%C"), " "); // %C
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%P"), " "); // %P
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%Q"), " "); // %Q

    g1->desc->output = {};
    QCOMPARE(do_abandon(g1, str_hsh(qPrintable(names[0]))), ReturnValue::eSUCCESS);
    QCOMPARE(g1->desc->output, "You abandon: .\nYou stop following Agis.\n");
    g1->desc->output = {};
    QCOMPARE(p1->desc->output, "Thalanil abandons: .\nThalanil stops following you.\n");
    p1->desc->output = {};

    QCOMPARE(p1->do_hit({g1->getName()}), ReturnValue::eFAILURE);
    QCOMPARE(p1->desc->output, "You are too new in this realm to make enemies!\n");
    p1->desc->output = {};
    p1->setLevel(10);
    g1->setLevel(10);
    g2->setLevel(10);
    g1->setHP(1000);
    g2->setHP(1000);
    // 14905, 2256, 3181
    QVERIFY(dc.obj_index.contains(14905));
    QVERIFY(dc.obj_index.contains(2256));
    QVERIFY(dc.obj_index.contains(3181));
    QVERIFY(dc.obj_index.contains(107));
    QVERIFY(dc.obj_index.contains(108));
    QVERIFY(dc.obj_index.contains(7004));
    QVERIFY(obj_to_char(clone_object(14905), p1));
    QVERIFY(obj_to_char(clone_object(2256), p1));
    QVERIFY(obj_to_char(clone_object(3181), p1));
    QVERIFY(obj_to_char(clone_object(107), p1));
    QVERIFY(obj_to_char(clone_object(108), p1));
    QVERIFY(obj_to_char(clone_object(7004), p1));

    p1->setClass(CLASS_MAGE);
    auto spell = find_skills_by_name("create_golem");
    QVERIFY(!spell.empty());

    p1->learn_skill(spell.first(), 100, 100);
    QCOMPARE(p1->desc->output, "");

    p1->desc->output = {};
    p1->setLevel(OVERSEER);
    QCOMPARE(do_cast(p1, str_hsh("'create golem' iron")), ReturnValue::eSUCCESS);
    p1->setLevel(10);
    QCOMPARE(p1->desc->output, "Ok.\nAdding in the final ingredient, your golem increases in strength!\nAn enchanted iron golem starts following you.\nThere is a grinding and shrieking of metal as an iron golem is slowly formed.\n");
    p1->desc->output = {};
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%Y"), "\u001B[32m100\u001B[0m\u001B[37m "); // %Y

    QCOMPARE(p1->do_hit({g1->getName()}), ReturnValue::eSUCCESS);
    QCOMPARE(p1->desc->output, "Your hit misses Thalanil.\n");
    QCOMPARE(p1->fighting->fighting, p1);
    g2->desc->output = {};
    QCOMPARE(g2->do_join({names[0]}), ReturnValue::eSUCCESS);
    QCOMPARE(g2->desc->output, "ARGGGGG!!!! *** K I L L ***!!!!.\nYour hit tickles Thalanil.\n");
    g2->desc->output = {};

    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%C"), "<\u001B[32ma few scratches\u001B[0m\u001B[37m> "); // %C

    // QCOMPARE(p1->get_parsed_legacy_prompt_variable("%D"), "cloudless ");                         // %D
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%E"), "\u001B[32m2340\u001B[0m\u001B[37m ");              // %E
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%F"), "(\u001B[31mbleeding freely\u001B[0m\u001B[37m) "); // %F

    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%G"), "2 ");    // %G
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%H"), "2348 "); // %H
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%I"), "99 ");   // %I
    QVERIFY(isSet(p1->player->toggles, Player::PLR_ANSI));
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%J"), "\u001B[32m2340\u001B[0m\u001B[37m ");              // %J
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%K"), "1234 ");                                           // %K
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%L"), "99 ");                                             // %L
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%M"), "3456 ");                                           // %M
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%N"), "92 ");                                             // %N
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%O"), "2222 ");                                           // %O
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%P"), "\u001B[32mAgis\u001B[0m\u001B[37m ");              // %P
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%Q"), "\u001B[31mThalanil\u001B[0m\u001B[37m ");          // %Q
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%R"), "\u001B[32m3014\u001B[0m\u001B[37m ");              // %R
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%S"), "4444 ");                                           // %S
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%T"), "[\u001B[32ma few scratches\u001B[0m\u001B[37m] "); // %T
    p1->desc->output = {};
    QCOMPARE(do_promote(p1, str_hsh(qUtf8Printable(names[2]))), ReturnValue::eSUCCESS);
    QCOMPARE(p1->desc->output, "You step down, appointing Elluin as the new leader.\nElluin stops following you.\nReptar stops following you.\nDakath stops following you.\n");
    p1->desc->output = {};
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%T"), "[\u001B[32ma few scratches\u001B[0m\u001B[37m] "); // %T
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%U"), "\u001B[32m2340\u001B[0m\u001B[37m ");              // %U
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%V"), "4587 ");                                           // %V
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%W"), "99 ");                                             // %W
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%X"), "200000 ");                                         // %X

    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%Z"), "\u001B[31m4\u001B[0m\u001B[37m ");    // %Z
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%["), "%[ ");                                // %[
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%\\"), "%\\ ");                              // %
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%]"), "%] ");                                // %]
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%^"), "%^ ");                                // %^
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%_"), "%_ ");                                // %_
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%`"), "%` ");                                // %`
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%a"), "123 ");                               // %a
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%b"), "Elluin ");                            // %b
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%c"), "<a few scratches> ");                 // %c
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%d"), "night time ");                        // %d
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%e"), "Agis ");                              // %e
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%f"), "(bleeding freely) ");                 // %f
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%g"), "40000 ");                             // %g
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%h"), "2340 ");                              // %h
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%i"), "\u001B[32m2340\u001B[0m\u001B[37m "); // %i
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%j"), "Dakath ");                            // %j
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%k"), "1230 ");                              // %k
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%l"), "\u001B[32m1230\u001B[0m\u001B[37m "); // %l
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%m"), "3200 ");                              // %m
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%n"), "\u001B[32m3200\u001B[0m\u001B[37m "); // %n
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%o"), "%o ");                                // %o
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%p"), "Agis ");                              // %p
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%q"), "Thalanil ");                          // %q
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%r"), "\n");                                 // %r
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%s"), "city ");                              // %s
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%t"), "[a few scratches] ");                 // %t
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%u"), "Reptar ");                            // %u
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%v"), "4560 ");                              // %v
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%w"), "\u001B[32m4560\u001B[0m\u001B[37m "); // %w
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%x"), "0 ");                                 // %x
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%y"), "excellent condition ");               // %y
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%z"), "0 ");                                 // %z
    p1->player->wizinvis = 105;
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%z"), "105 ");
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%{wizinvis}"), "105 ");
    p1->player->wizinvis = 0;
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%{"), "%{ "); // %{
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%|"), "%| "); // %|
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%}"), "%} "); // %}
    QCOMPARE(p1->get_parsed_legacy_prompt_variable("%~"), "%~ "); // %~
  }

  void test_redeem_trader()
  {
    DC::config cf;
    cf.sql = false;
    DC dc(cf);
    dc.boot_db();
    dc.random_ = QRandomGenerator(0);

    QCOMPARE(get_vnum(QStringLiteral("v0")), 0);
    QCOMPARE(get_vnum(QStringLiteral("0")), 0);
    QCOMPARE(get_vnum(QStringLiteral("1")), 1);
    QCOMPARE(get_vnum(QStringLiteral("v1")), 1);

    QCOMPARE(get_objindex_vnum(QStringLiteral("v0")), nullptr);
    QCOMPARE_NE(get_objindex_vnum(QStringLiteral("v1")), nullptr);
    QCOMPARE_NE(get_objindex_vnum(QStringLiteral("v99")), nullptr);

    QCOMPARE(get_obj_vnum(QStringLiteral("v0")), nullptr);
    QCOMPARE(get_obj_vnum(QStringLiteral("v1")), nullptr);
    QCOMPARE_NE(get_obj_vnum(QStringLiteral("v99")), nullptr);

    QCOMPARE(DC::getInstance()->obj_index[get_obj_vnum(QStringLiteral("v99"))->vnum_].vnum(), 99);
    QCOMPARE(get_obj_vnum(QStringLiteral("v99"))->carried_by, nullptr);
    QCOMPARE(DC::getInstance()->obj_index[get_objindex_vnum(QStringLiteral("v1"))->vnum_].vnum(), 1);
    QCOMPARE(get_objindex_vnum(QStringLiteral("v1"))->carried_by, nullptr);
    QCOMPARE(DC::getInstance()->obj_index[get_objindex_vnum(QStringLiteral("v99"))->vnum_].vnum(), 99);
    QCOMPARE(get_objindex_vnum(QStringLiteral("v99"))->carried_by, nullptr);
  }

  void test_gmcp()
  {
    DC::config cf;
    cf.sql = false;
    DC dc(cf);
    dc.boot_db();

    int fds[2];
    QCOMPARE(pipe(fds), 0);
    QCOMPARE(fcntl(fds[0], F_SETFL, O_NONBLOCK), 0);
    auto sent = [&fds]()
    {
      char buffer[1024] = {};
      auto bytes_read = read(fds[0], buffer, sizeof(buffer));
      return bytes_read > 0 ? QByteArray(buffer, bytes_read) : QByteArray();
    };

    const QByteArray sb = QByteArrayLiteral("\xFF\xFA\xC9");
    const QByteArray se = QByteArrayLiteral("\xFF\xF0");

    Connection conn;
    conn.descriptor = fds[1];

    QCOMPARE(conn.parseTelnet(sb + "Core.Supports.Set [\"Char 1\"]" + se + "look\n"), QByteArrayLiteral("look\n"));
    QVERIFY(!conn.gmcp);
    QVERIFY(conn.gmcp_supports.isEmpty());

    QCOMPARE(conn.parseTelnet(QByteArrayLiteral("north\n\xFF\xFD\xC9south\n\xFF\xF9\xFF")), QByteArrayLiteral("north\nsouth\n"));
    QVERIFY(conn.gmcp);
    QVERIFY(!conn.server_size_echo);
    QCOMPARE(conn.parseTelnet(QByteArrayLiteral("\xFD\x01") + "east\n"), QByteArrayLiteral("east\n"));
    QVERIFY(conn.server_size_echo);

    QCOMPARE(conn.parseTelnet(sb + "Core.Hello {\"client\":\"Mudlet\","), QByteArray());
    QCOMPARE(conn.parseTelnet(QByteArrayLiteral("\"version\":\"4.19\"}\xFF")), QByteArray());
    QCOMPARE(conn.parseTelnet(QByteArrayLiteral("\xF0west\n")), QByteArrayLiteral("west\n"));
    QCOMPARE(conn.gmcp_client, QStringLiteral("Mudlet"));
    QCOMPARE(conn.gmcp_client_version, QStringLiteral("4.19"));

    QVERIFY(!conn.supportsGMCP(QStringLiteral("Char.Vitals")));
    conn.parseTelnet(sb + "core.supports.set [\"Char 1\", \"Room 1\"]" + se);
    QVERIFY(conn.supportsGMCP(QStringLiteral("Char.Vitals")));
    QVERIFY(conn.supportsGMCP(QStringLiteral("Room")));
    QVERIFY(!conn.supportsGMCP(QStringLiteral("Character")));
    conn.parseTelnet(sb + "Core.Supports.Remove [\"Room\"]" + se);
    QVERIFY(!conn.supportsGMCP(QStringLiteral("Room")));
    conn.parseTelnet(sb + "Core.Supports.Add [\"Comm.Channel 1\"]" + se);
    QVERIFY(conn.supportsGMCP(QStringLiteral("Comm.Channel.Text")));
    QVERIFY(!conn.supportsGMCP(QStringLiteral("Comm")));

    QCOMPARE(sent(), QByteArray());
    conn.parseTelnet(sb + "Core.Ping" + se);
    QCOMPARE(sent(), sb + "Core.Ping" + se);

    QByteArray oversized = sb + "Core.Hello {\"client\":\"";
    oversized += QByteArray(Connection::MAX_SUBNEGOTIATION_LENGTH * 2, 'x');
    oversized += QByteArrayLiteral("\"}\xFF\xF0up\n");
    QCOMPARE(conn.parseTelnet(oversized), QByteArrayLiteral("up\n"));
    QCOMPARE(conn.gmcp_client, QStringLiteral("Mudlet"));

    auto ch = new Character(&dc);
    ch->setName(QStringLiteral("Testgmcp"));
    ch->player = new Player;
    ch->setType(Character::Type::Player);
    ch->hit = 100;
    ch->max_hit = 200;
    ch->mana = 30;
    ch->max_mana = 40;
    ch->max_move = 60;
    ch->setMove(50);
    ch->ki = 7;
    ch->max_ki = 8;
    ch->desc = &conn;
    conn.character = ch;

    conn.updateGMCP();
    auto message = sent();
    QVERIFY(message.startsWith(sb + "Char.Vitals {"));
    QVERIFY(message.endsWith(QByteArrayLiteral("}\xFF\xF0")));
    auto vitals = QJsonDocument::fromJson(message.sliced(15, message.size() - 17)).object();
    QCOMPARE(vitals.size(), 8);
    QCOMPARE(vitals[QStringLiteral("hp")].toInt(), 100);
    QCOMPARE(vitals[QStringLiteral("maxhp")].toInt(), hit_limit(ch));
    QCOMPARE(vitals[QStringLiteral("mana")].toInt(), 30);
    QCOMPARE(vitals[QStringLiteral("maxmana")].toInt(), 40);
    QCOMPARE(vitals[QStringLiteral("move")].toInt(), 50);
    QCOMPARE(vitals[QStringLiteral("maxmove")].toInt(), ch->move_limit());
    QCOMPARE(vitals[QStringLiteral("ki")].toInt(), 7);
    QCOMPARE(vitals[QStringLiteral("maxki")].toInt(), 8);

    conn.updateGMCP();
    QCOMPARE(sent(), QByteArray());

    ch->hit = 90;
    conn.updateGMCP();
    message = sent();
    QCOMPARE(QJsonDocument::fromJson(message.sliced(15, message.size() - 17)).object()[QStringLiteral("hp")].toInt(), 90);

    conn.parseTelnet(sb + "Core.Supports.Set [\"Room.Info 1\"]" + se);
    QCOMPARE(move_char(ch, 3014), ReturnValue::eSUCCESS);
    auto &room = dc.world[3014];
    auto visible_exits = [&room]()
    {
      QStringList exits;
      for (auto door = 0; door < 6; door++)
        if (room.dir_option[door] && !isSet(room.dir_option[door]->exit_info, EX_HIDDEN))
          exits += QStringLiteral("neswud").mid(door, 1);
      return exits;
    };
    QVERIFY(!visible_exits().isEmpty());
    const auto hidden_door = QStringLiteral("neswud").indexOf(visible_exits().first());

    ch->player->holyLite = false;
    SETBIT(ch->affected_by, AFF_BLIND);
    conn.updateGMCP();
    message = sent();
    QCOMPARE(message, sb + "Room.Info {\"num\":3014}" + se);
    REMBIT(ch->affected_by, AFF_BLIND);

    const bool dark = room.isDark();
    conn.updateGMCP();
    message = sent();
    QVERIFY(message.startsWith(sb + "Room.Info {"));
    auto info = QJsonDocument::fromJson(message.sliced(13, message.size() - 15)).object();
    QCOMPARE(info[QStringLiteral("num")].toInt(), 3014);
    if (!dark)
    {
      QVERIFY(!info[QStringLiteral("name")].toString().contains(u'$'));
      QVERIFY(!info[QStringLiteral("zone")].toString().contains(u'$'));
      QCOMPARE(info[QStringLiteral("zone")].toString(), info[QStringLiteral("zone")].toString().trimmed());
      QCOMPARE(info[QStringLiteral("exits")].toObject().keys().size(), visible_exits().size());
      for (const auto &direction : visible_exits())
        QVERIFY(info[QStringLiteral("exits")].toObject().contains(direction));

      conn.updateGMCP();
      QCOMPARE(sent(), QByteArray());

      const auto saved_exit_info = room.dir_option[hidden_door]->exit_info;
      room.dir_option[hidden_door]->exit_info |= EX_ISDOOR | EX_CLOSED | EX_HIDDEN;
      const auto saved_name = room.name;
      room.name = QStringLiteral(" $B$4Red$R costs $$5 ");
      conn.updateGMCP();
      message = sent();
      room.name = saved_name;
      info = QJsonDocument::fromJson(message.sliced(13, message.size() - 15)).object();
      QCOMPARE(info[QStringLiteral("name")].toString(), QStringLiteral("Red costs $5"));
      QVERIFY(!info[QStringLiteral("exits")].toObject().contains(QStringLiteral("neswud").mid(hidden_door, 1)));

      room.dir_option[hidden_door]->exit_info = saved_exit_info;
      conn.updateGMCP();
      message = sent();
      info = QJsonDocument::fromJson(message.sliced(13, message.size() - 15)).object();
      QVERIFY(info[QStringLiteral("exits")].toObject().contains(QStringLiteral("neswud").mid(hidden_door, 1)));
    }

    auto sent_all = [&sent]()
    {
      QByteArray all;
      for (auto chunk = sent(); !chunk.isEmpty(); chunk = sent())
        all += chunk;
      return all;
    };
    auto payload = [&sb, &se](const QByteArray &all, const QByteArray &package)
    {
      const auto start = all.indexOf(sb + package + ' ');
      if (start == -1)
        return QJsonDocument();
      const auto begin = start + sb.size() + package.size() + 1;
      return QJsonDocument::fromJson(all.sliced(begin, all.indexOf(se, begin) - begin));
    };

    conn.parseTelnet(sb + "Core.Supports.Set [\"Char 1\", \"Room 1\", \"Comm 1\", \"Group 1\"]" + se);
    ch->title = QStringLiteral("the $4Red$R");
    ch->skills[1].skillnum = 1;
    ch->skills[1].learned = 75;
    conn.updateGMCP();
    auto all = sent_all();
    QCOMPARE(payload(all, "Char.Name")[QStringLiteral("fullname")].toString(), QStringLiteral("Testgmcp the Red"));
    QCOMPARE(payload(all, "Char.Status")[QStringLiteral("name")].toString(), QStringLiteral("Testgmcp"));
    QCOMPARE(payload(all, "Char.Status")[QStringLiteral("fighting")].toString(), QString());
    QVERIFY(payload(all, "Char.Base").isObject());
    QVERIFY(payload(all, "Char.Stats").object().contains(QStringLiteral("hitroll")));
    QCOMPARE(payload(all, "Char.MaxStats")[QStringLiteral("maxhp")].toInt(), hit_limit(ch));
    QVERIFY(all.contains(sb + "Char.Affects.List []" + se));
    QCOMPARE(payload(all, "Char.Skills.Groups")[0][QStringLiteral("name")].toString(), QStringLiteral("spells"));
    QVERIFY(all.contains(sb + "Char.Items.List {\"items\":[],\"location\":\"inv\"}" + se));
    QVERIFY(all.contains("\"location\":\"room\"}" + se));
    QVERIFY(all.contains(sb + "Room.Players []" + se));
    QVERIFY(all.contains(sb + "Group.Info {}" + se));
    QCOMPARE(payload(all, "Comm.Channel.List").array().size(), qsizetype(9));

    for (auto pass = 0; pass < 60; pass++)
      conn.updateGMCP();
    QCOMPARE(sent_all(), QByteArray());

    conn.parseTelnet(sb + "Char.Skills.Get {\"group\":\"spells\"}" + se);
    all = sent_all();
    QCOMPARE(payload(all, "Char.Skills.List")[QStringLiteral("descs")][0].toString(), QStringLiteral("75%"));
    const auto spell_name = payload(all, "Char.Skills.List")[QStringLiteral("list")][0].toString();
    QVERIFY(!spell_name.isEmpty());
    conn.parseTelnet(sb + "Char.Skills.Get {\"group\":\"spells\",\"name\":\"" + spell_name.toUpper().toUtf8() + "\"}" + se);
    QCOMPARE(payload(sent_all(), "Char.Skills.Info")[QStringLiteral("info")].toString(), QStringLiteral("Learned: 75%"));

    gmcp_channel(ch, QStringLiteral("gossip"), ch, QStringLiteral("$5$BYou gossip 'hi'$R"));
    QCOMPARE(sent_all(), sb + "Comm.Channel.Text {\"channel\":\"gossip\",\"talker\":\"Testgmcp\",\"text\":\"You gossip 'hi'\"}" + se);

    int mortal_fds[2];
    QCOMPARE(pipe(mortal_fds), 0);
    QCOMPARE(fcntl(mortal_fds[0], F_SETFL, O_NONBLOCK), 0);
    auto mortal_sent_all = [&mortal_fds]()
    {
      QByteArray all;
      char buffer[1024] = {};
      for (auto bytes_read = read(mortal_fds[0], buffer, sizeof(buffer)); bytes_read > 0; bytes_read = read(mortal_fds[0], buffer, sizeof(buffer)))
        all += QByteArray(buffer, bytes_read);
      return all;
    };

    Connection mortal_conn;
    mortal_conn.descriptor = mortal_fds[1];
    mortal_conn.parseTelnet(QByteArrayLiteral("\xFF\xFD\xC9") + sb + "Core.Supports.Set [\"Comm 1\"]" + se);
    QVERIFY(mortal_conn.supportsGMCP(QStringLiteral("Comm.Channel.Text")));
    auto mortal = new Character(&dc);
    mortal->setName(QStringLiteral("Testmortal"));
    mortal->player = new Player;
    mortal->setType(Character::Type::Player);
    mortal->setLevel(IMMORTAL - 1);
    mortal->desc = &mortal_conn;
    mortal_conn.character = mortal;
    QCOMPARE(move_char(mortal, 3014), ReturnValue::eSUCCESS);

    auto speaker = new Character(&dc);
    speaker->setName(QStringLiteral("Testimm"));
    speaker->player = new Player;
    speaker->setType(Character::Type::Player);
    speaker->setLevel(IMMORTAL);
    speaker->skills[COMMAND_IMP_CHAN].skillnum = COMMAND_IMP_CHAN;
    speaker->skills[COMMAND_IMP_CHAN].learned = 1;
    QCOMPARE(move_char(speaker, 3014), ReturnValue::eSUCCESS);

    ch->setLevel(IMMORTAL);
    dc.descriptor_list = &conn;
    conn.next = &mortal_conn;
    sent_all();
    mortal_sent_all();

    do_wiz(speaker, "hello", cmd_t::IMMORT);
    all = sent_all();
    QCOMPARE(payload(all, "Comm.Channel.Text")[QStringLiteral("channel")].toString(), QStringLiteral("immort"));
    QCOMPARE(payload(all, "Comm.Channel.Text")[QStringLiteral("text")].toString(), QStringLiteral("Testimm: hello"));
    QCOMPARE(mortal_sent_all(), QByteArray());

    do_wiz(ch, "mine", cmd_t::IMMORT);
    all = sent_all();
    QCOMPARE(payload(all, "Comm.Channel.Text")[QStringLiteral("channel")].toString(), QStringLiteral("immort"));
    QCOMPARE(payload(all, "Comm.Channel.Text")[QStringLiteral("text")].toString(), QStringLiteral("Testgmcp: mine"));
    QCOMPARE(mortal_sent_all(), QByteArray());

    do_wiz(speaker, "secret", cmd_t::IMPCHAN);
    QCOMPARE(sent_all(), QByteArray());
    QCOMPARE(mortal_sent_all(), QByteArray());

    for (auto pass = 0; pass < 30; pass++)
    {
      conn.updateGMCP();
      mortal_conn.updateGMCP();
    }
    QCOMPARE(payload(sent_all(), "Comm.Channel.List").array().size(), qsizetype(10));
    auto mortal_all = mortal_sent_all();
    QCOMPARE(payload(mortal_all, "Comm.Channel.List").array().size(), qsizetype(9));
    QVERIFY(!mortal_all.contains("immort"));
    QVERIFY(!mortal_all.contains("impchan"));

    ch->skills[COMMAND_IMP_CHAN].skillnum = COMMAND_IMP_CHAN;
    ch->skills[COMMAND_IMP_CHAN].learned = 1;
    do_wiz(speaker, "secret", cmd_t::IMPCHAN);
    all = sent_all();
    QCOMPARE(payload(all, "Comm.Channel.Text")[QStringLiteral("channel")].toString(), QStringLiteral("impchan"));
    QCOMPARE(payload(all, "Comm.Channel.Text")[QStringLiteral("text")].toString(), QStringLiteral("Testimm> secret"));
    QCOMPARE(mortal_sent_all(), QByteArray());

    for (auto pass = 0; pass < 30; pass++)
    {
      conn.updateGMCP();
      mortal_conn.updateGMCP();
    }
    QCOMPARE(payload(sent_all(), "Comm.Channel.List").array().size(), qsizetype(11));
    QVERIFY(!mortal_sent_all().contains("impchan"));

    dc.descriptor_list = nullptr;
    conn.next = nullptr;
    mortal_conn.character = nullptr;
    mortal->desc = nullptr;
    close(mortal_fds[0]);
    close(mortal_fds[1]);

    conn.sendGMCPWrongDir(0);
    QCOMPARE(sent_all(), sb + "Room.WrongDir \"n\"" + se);

    conn.parseTelnet(sb + "Char.Items.Inv" + se);
    for (auto pass = 0; pass < 30; pass++)
      conn.updateGMCP();
    QCOMPARE(sent_all(), sb + "Char.Items.List {\"items\":[],\"location\":\"inv\"}" + se);

    {
      ch->player->holyLite = true;
      QList<ObjectPtr> objects;
      for (auto i = 0; i < 3; i++)
      {
        objects += clone_object(1);
        QVERIFY(obj_to_room(objects.last(), ch->in_room));
      }
      for (auto pass = 0; pass < 30; pass++)
        conn.updateGMCP();
      const auto list = payload(sent_all(), "Char.Items.List");
      QCOMPARE(list[QStringLiteral("location")].toString(), QStringLiteral("room"));
      QList<QJsonObject> grouped;
      for (const auto &entry : list[QStringLiteral("items")].toArray())
        if (entry[QStringLiteral("id")].toInteger() == 1)
          grouped += entry.toObject();
      QCOMPARE(grouped.size(), 1);
      QCOMPARE(grouped.first()[QStringLiteral("count")].toInt(), 3);
      for (const auto &obj : objects)
        extract_obj(obj);
      ch->player->holyLite = false;
      for (auto pass = 0; pass < 30; pass++)
        conn.updateGMCP();
      sent_all();
    }

    conn.parseTelnet(sb + "Core.Supports.Set [\"Char.Vitals 1\"]" + se);
    conn.updateGMCP();
    QVERIFY(sent().startsWith(sb + "Char.Vitals {"));

    conn.parseTelnet(QByteArrayLiteral("\xFF\xFE\xC9"));
    QVERIFY(!conn.gmcp);
    ch->hit = 80;
    conn.updateGMCP();
    QCOMPARE(sent(), QByteArray());

    conn.character = nullptr;
    ch->desc = nullptr;
    close(fds[0]);
    close(fds[1]);
  }

  void test_qflags()
  {
    QCOMPARE(QFlagsToStrings<ObjectPositions>().size(), 19);
    QCOMPARE(QFlagsToStrings<ObjectPositions>().first(), QStringLiteral("TAKE"));
    QCOMPARE(QFlagsToStrings<ObjectPositions>().last(), QStringLiteral("EAR"));
    Object obj;
    obj.obj_flags.wear_flags = {TAKE, SHIELD};
    QVERIFY(obj.obj_flags.wear_flags.testFlag(TAKE));
    QVERIFY(CAN_WEAR(&obj, TAKE));
    QVERIFY(obj.obj_flags.wear_flags.testFlag(SHIELD));
    QVERIFY(CAN_WEAR(&obj, SHIELD));
    QVERIFY(!obj.obj_flags.wear_flags.testFlag(EAR));
    QCOMPARE(QFlagsToStrings(obj.obj_flags.wear_flags), QStringLiteral("TAKE SHIELD"));
  }
};

QTEST_MAIN(TestDC)
#include "testDC.moc"
