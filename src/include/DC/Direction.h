#pragma once
#include <DC/common.h>
#include <qtypes.h>
#include <QString>
#include <QMap>

template <class Key, class T>
class QMap;

class Direction
{
public:
  enum Type : quint8
  {
    NORTH = 0,
    EAST = 1,
    SOUTH = 2,
    WEST = 3,
    UP = 4,
    DOWN = 5,
    UNDEFINED
  };
  Direction();
  Direction(Type value);
  Direction(QString string);
  constexpr operator Type() const
  {
    return value_;
  }
  [[nodiscard]] QString toString(void) const;
  [[nodiscard]] cmd_t toCommand(void) const;
  [[nodiscard]] Direction getReverse(void) const;

private:
  const static QMap<Type, QString> TypeToString_;
  const static QMap<Type, QString> TypeToStringAlt_;
  const static QMap<QString, Type> StringToType_;

  Type value_;
  bool valid_;
};

Direction reverse_direction(Direction dir);