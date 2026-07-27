#pragma once
#include <vector>

struct Request {
  int timestamp; // zegar lamporta
  int rank;      // id procesu (nadawcy)
  int busId;     // id busa o który ubiega się proces
  int weight;    // waga towaru

  bool operator<(const Request &o) const {
    if (timestamp != o.timestamp)
      return timestamp < o.timestamp;
    return rank < o.rank;
  }

  bool operator==(const Request &o) const {
    return rank == o.rank && timestamp == o.timestamp;
  }
};

enum MsgTag {
  TAG_REQUEST = 1,
  TAG_ACK = 2,
  TAG_DEPART = 3,
  TAG_RETURN = 4,
  TAG_DRIVE = 5
};