#pragma once
#include "message.h"
#include <condition_variable>
#include <mutex>
#include <set>
#include <vector>

enum State { REST, WAIT, IN_BUS, DRIVING };

struct ProcessState {
  int rank, size; // rank, łączna liczba procesów
  int P, B;       // pojemność busa, liczba busów
  int clock = 0;  // zegar lamporta
  State state = REST;

  std::multiset<Request> queue; // globalna kolejka
  std::vector<int> last_msg_ack;

  Request my_req;
  int my_bus_id = -1;

  bool drive_sent = false;  

  std::mutex mtx;
  std::condition_variable cv;
  bool need_check = false; // weryfikacja wyjścia
};

void handle_message(ProcessState &ps, int tag, int *buf, int sender);

void run_state(ProcessState &ps);

void handle_rest(ProcessState &ps);

void on_request(ProcessState &ps, int *buf, int sender);

void on_return(ProcessState &ps, int *buf, const std::vector<int> &passengers);

void on_drive(ProcessState &ps, int *buf);

void verify_entry(ProcessState &ps);

void broadcast_depart(ProcessState &ps);

void broadcast_return(ProcessState &ps, const std::vector<int> &passengers);

void remove_passenger_from_queue(ProcessState &ps, int bus_id, int p_rank);

void run_driving(ProcessState &ps);

int choose_bus(const ProcessState &ps);

bool is_stable(int my_timestamp, const std::vector<int> &last_msg_ack,
               int my_rank, int N);
