#include "state.h"
#include "message.h"
#include "mpi.h"
#include <mutex>
#include <thread>
#include <iostream>
#include <cstdlib>

#ifndef MAX_WEIGHT
#define MAX_WEIGHT 5
#endif

void handle_message(ProcessState &ps, int tag, int *buf, int sender) {
  switch (tag) {
  case TAG_REQUEST:
    // wstawienie do kolejki + wysłanie ack
    on_request(ps, buf, sender);
    break;
  case TAG_ACK:
  case TAG_DEPART:
    break;
  case TAG_DRIVE:
    if (ps.state == IN_BUS || ps.state == WAIT)
      on_drive(ps, buf);
    break;
  }
}

void run_state(ProcessState &ps) {
  while (true) {
    {
      std::unique_lock<std::mutex> lk(ps.mtx);
      // czeka na powiadomienie lub stan wymagający działania
      ps.cv.wait(lk, [&ps] {
        return ps.need_check || ps.state == REST || ps.state == DRIVING;
      });
      ps.need_check = false;
    }

    State s;
    {
      std::lock_guard<std::mutex> lk(ps.mtx);
      s = ps.state;
    }

    switch (s) {
    case REST:
      // śpij i wyślij request
      handle_rest(ps);
      break;
    case WAIT: {
      // sprawdz czy mozna wejsc do busa
      std::lock_guard<std::mutex> lk(ps.mtx);
      verify_entry(ps);
      break;
    }
    case IN_BUS:
      // comm_thread zmiania stan
      break;
    case DRIVING:
      // śpi i wysyla RETURN
      run_driving(ps);
      break;
    }
  }
}

void handle_rest(ProcessState &ps) {
  // Wpisanie komunikatu REST
  {
    std::lock_guard<std::mutex> lk(ps.mtx);
    ps.clock++;
    std::cout << "[" << ps.rank << "] [t" << ps.clock << "] Odpoczywam \n";
  }

  // Losowy czas oczekiwania pomiędzy stanami
  std::this_thread::sleep_for(
      std::chrono::milliseconds(500 + std::rand() % 1500));

  std::lock_guard<std::mutex> lk(ps.mtx);
  ps.clock++;
  
  ps.state = WAIT;
  ps.drive_sent = false;

  ps.my_bus_id = choose_bus(ps);
  
  int weight = 1 + std::rand() % std::min(MAX_WEIGHT, ps.P);

  ps.my_req = {ps.clock, ps.rank, ps.my_bus_id, weight};
  ps.queue.insert(ps.my_req);
  std::cout << "[" << ps.rank << "] [t" << ps.clock
            << "] Rozpoczynam staranie o sekcję krytyczną (bus " << ps.my_bus_id
            << ", waga paczki: " << weight << ")\n";

  int buf[6] = {ps.clock, ps.rank, ps.my_bus_id, weight, 0, 0};

  for (int i = 0; i < ps.size; i++) {
    if (i == ps.rank)
      continue;
    MPI_Send(buf, 6, MPI_INT, i, TAG_REQUEST, MPI_COMM_WORLD);
  }
}

void on_request(ProcessState &ps, int *buf, int sender) {
  Request r = {buf[0], sender, buf[2], buf[3]};
  ps.queue.insert(r);

  // Odesłanie ACK
  ps.clock++;
  int ack[6] = {ps.clock, ps.rank, 0, 0, 0, 0};

  MPI_Send(ack, 6, MPI_INT, sender, TAG_ACK, MPI_COMM_WORLD);
}

void broadcast_depart(ProcessState &ps) {
  ps.clock++;
  int buf[6] = {ps.clock, ps.rank, ps.my_bus_id, 0, 0, 0};
  for (int i = 0; i < ps.size; i++) {
    if (i == ps.rank)
      continue;
    MPI_Send(buf, 6, MPI_INT, i, TAG_DEPART, MPI_COMM_WORLD);
  }
}

void remove_passenger_from_queue(ProcessState &ps, int bus_id, int p_rank) {
  for (auto it = ps.queue.begin(); it != ps.queue.end(); it++) {
    if (it->rank == p_rank && it->busId == bus_id) {
      ps.queue.erase(it);
      return;
    }
  }
}

void verify_entry(ProcessState &ps) {
  // Sprawdzenie stabilności
  if (!is_stable(ps.my_req.timestamp, ps.last_msg_ack, ps.rank, ps.size))
    return;

  // Obliczenie sumy wag dla busa
  int total = 0;
  bool found_mine = false;
  int last_fit_rank = -1;

  for (const auto &r : ps.queue) {
    if (r.busId != ps.my_bus_id)
      continue;

    if (total + r.weight <= ps.P) {
      // r mieści się w busie
      total += r.weight;
      last_fit_rank = r.rank;
      if (r == ps.my_req) {
        found_mine = true;
        break;
      }
    } else {
      // r nie zmieścił się w busie
      if (r == ps.my_req) {
        
        // wyślij DRIVE do last_fit tylko raz w danym cyklu WAIT
        if (!ps.drive_sent && last_fit_rank != -1) {
          ps.clock++;
        
          int buf[6] = {ps.clock, ps.rank, ps.my_bus_id, 0, 0, 0};
          MPI_Send(buf, 6, MPI_INT, last_fit_rank, TAG_DRIVE, MPI_COMM_WORLD);
          ps.drive_sent = true; // Zaznacz, że sygnał już wysłano
          
          std::cout << "[" << ps.rank << "] [t" << ps.clock
                      << "] Moja paczka (waga: " << r.weight << ") przepełnia bus " 
                      << ps.my_bus_id << " (pojemność " << ps.P 
                      << "). Wysyłam DRIVE do [" << last_fit_rank << "]\n";
        }
      }
      // nie udało się wejść, wróć do czekania
      return;
    }
  }

  if (!found_mine)
    // ządanie jest niestabilne
    return;

  // Decyzja
  if (total == ps.P) {
    std::cout << "[" << ps.rank << "] [t" << ps.clock
              << "] Wchodzę do busa " << ps.my_bus_id 
              << " (waga: " << total << "/" << ps.P << ") -> Przejmuję rolę kierowcy.\n";
    ps.state = DRIVING;
    broadcast_depart(ps);
  } else {
    // total < P
    std::cout << "[" << ps.rank << "] [t" << ps.clock
              << "] Wchodzę do busa " << ps.my_bus_id 
              << " (waga w środku: " << total << "/" << ps.P << ") i czekam w sekcji.\n";
    ps.state = IN_BUS;
  }
}


// Odbiór DRIVE
void on_drive(ProcessState &ps, int *buf) {
  std::cout << "[" << ps.rank << "] [t" << ps.clock
            << "] Otrzymałem sygnał przepełnienia od [" << buf[1] 
            << "] -> Przejmuję rolę kierowcy busa " << ps.my_bus_id << ".\n";
  ps.state = DRIVING;
  broadcast_depart(ps);
}

// Odbiór RETURN
void on_return(ProcessState &ps, int *buf, const std::vector<int> &passengers) {
  int bus_id = buf[2];

  // Usunięcie pasazerów z kolejki
  for (int p : passengers)
    remove_passenger_from_queue(ps, bus_id, p);

  // Jezeli aktualny proces jest w IN_BUS lub WAIT i jest na liście pasazerów - wychodzi
  if (ps.state == IN_BUS || ps.state == WAIT) {
    for (int p : passengers) {
      if (p == ps.rank) {
        std::cout << "[" << ps.rank << "] [t" << ps.clock
                  << "] Wysiadam z busa " << bus_id << " (koniec sekcji krytycznej).\n";
        ps.state = REST;
        ps.drive_sent = false;
        return;
      }
    }
  }

  // Kolejka zmieniła się — pozwól ponownie wysłać DRIVE jeśli sytuacja się zmieniła
  if (ps.state == WAIT && bus_id == ps.my_bus_id) {
    ps.drive_sent = false;
  }
}

void run_driving(ProcessState &ps) {
  // Zbieranie listy pasazerów
  std::vector<int> passengers;
  {
    std::lock_guard<std::mutex> lk(ps.mtx);
    int total = 0;
    for (const auto &r : ps.queue) {
      if (r.busId != ps.my_bus_id)
        continue;
      if (total + r.weight > ps.P)
        break;
      total += r.weight;
      passengers.push_back(r.rank);
    }
    std::cout << "[" << ps.rank << "] [t" << ps.clock
              << "] Bus " << ps.my_bus_id << " wyruszył do miasta jako kierowca.\n";
  }

  // Symulacja przejazdu
  std::this_thread::sleep_for(std::chrono::seconds(2));

  {
    std::lock_guard<std::mutex> lk(ps.mtx);
    ps.clock++;
    std::cout << "[" << ps.rank << "] [t" << ps.clock
              << "] Bus " << ps.my_bus_id << " wrócił z miasta. Zwalniam sekcję krytyczną.\n";

    broadcast_return(ps, passengers);

    for (int p : passengers)
      remove_passenger_from_queue(ps, ps.my_bus_id, p);

    ps.state = REST;
    ps.drive_sent = false;
  }
}

void broadcast_return(ProcessState &ps, const std::vector<int> &passengers) {
  int n = (int)passengers.size();
  int header[6] = {ps.clock, ps.rank, ps.my_bus_id, n, 0, 0};

  for (int i = 0; i < ps.size; i++) {
    if (i == ps.rank)
      continue;
    
    // Wiadomość 1 : header
    MPI_Send(header, 6, MPI_INT, i, TAG_RETURN, MPI_COMM_WORLD);
    
    // Wiadomość 2: passengers
    if (n > 0) {
      MPI_Send(passengers.data(), n, MPI_INT, i, TAG_RETURN, MPI_COMM_WORLD);
    }
  }
}

int choose_bus(const ProcessState &ps) {
    // Tablica do zliczania wag dla każdego z B busów
    std::vector<int> bus_weights(ps.B, 0);

    // Iteracja po globalnej kolejce żądań
    for (const auto &req : ps.queue) {
        if (req.busId >= 0 && req.busId < ps.B) {
            bus_weights[req.busId] += req.weight;
        }
    }

    // Znalezienie busa o najmniejszym obciążeniu
    int min_weight = bus_weights[0];
    int chosen_bus = 0;

    for (int i = 1; i < ps.B; i++) {
        if (bus_weights[i] < min_weight) {
            min_weight = bus_weights[i];
            chosen_bus = i;
        }
    }

    return chosen_bus;
}

bool is_stable(int my_timestamp, const std::vector<int> &last_msg_ack, int my_rank, int N) {
    for (int i = 0; i < N; i++) {
        if (i == my_rank) continue; // Nie sprawdzamy samego siebie
        
        // Warunek stabilności z instrukcji: wartość musi być ostro WIĘKSZA od T
        if (last_msg_ack[i] <= my_timestamp) {
            return false;
        }
    }
    return true;
}