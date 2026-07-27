#include "state.h"
#include <cstdlib>
#include <iostream>
#include <mpi.h>
#include <mutex>
#include <thread>
#include <vector>

#define MAX_WEIGHT 5

void comm_thread_func(ProcessState &ps) {
  int buf[6];
  MPI_Status status;

  while (true) {
    MPI_Recv(buf, 6, MPI_INT, MPI_ANY_SOURCE, MPI_ANY_TAG, MPI_COMM_WORLD,
             &status);
    int tag = status.MPI_TAG;
    int sender = status.MPI_SOURCE;
    int ts = buf[0];

    {
      std::lock_guard<std::mutex> lk(ps.mtx);
      ps.clock = std::max(ps.clock, ts) + 1;
      ps.last_msg_ack[sender] = std::max(ps.last_msg_ack[sender], ts);

      if (tag == TAG_RETURN) {
        int n_passengers = buf[3];
        std::vector<int> passengers(n_passengers);
        if (n_passengers > 0) {
          MPI_Recv(passengers.data(), n_passengers, MPI_INT,
                   sender, TAG_RETURN, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        }
        on_return(ps, buf, passengers);
      } else {
        handle_message(ps, tag, buf, sender);
      }

      ps.need_check = true;
    }
    ps.cv.notify_all();
  }
}

int main(int argc, char *argv[]) {
  int provided;
  MPI_Init_thread(&argc, &argv, MPI_THREAD_MULTIPLE, &provided);

  if (provided < MPI_THREAD_MULTIPLE) {
    std::cerr << "Brak wsparcia MPI_THREAD_MULTIPLE";
    MPI_Abort(MPI_COMM_WORLD, 1);
  }

  if (argc < 3) {
    std::cerr << "Uzycie: m[irun -n N ./dowozy P B\n]";
    MPI_Abort(MPI_COMM_WORLD, 1);
  }

  ProcessState ps;
  MPI_Comm_rank(MPI_COMM_WORLD, &ps.rank);
  MPI_Comm_size(MPI_COMM_WORLD, &ps.size);

  ps.P = std::atoi(argv[1]);
  ps.B = std::atoi(argv[2]);

  ps.last_msg_ack.assign(ps.size, 0);

  // Inicjalizacja generatora liczb losowych dla wag
  std::srand(ps.rank * 1234 + 42);

  std::thread comm(comm_thread_func, std::ref(ps));
  run_state(ps); // TODO
  comm.join();

  MPI_Finalize();
  return 0;
}