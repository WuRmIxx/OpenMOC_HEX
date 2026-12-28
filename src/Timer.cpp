#include "Timer.h"


std::map<std::string, double> Timer::_timer_splits;


/**
 * @brief Starts the Timer.
 * @details This method is similar to starting a stopwatch.
 */
void Timer::startTimer() {

  _start_times.push_back(omp_get_wtime());
}


/**
 * @brief Stops the Timer.
 * @details This method is similar to stopping a stopwatch.
 */
void Timer::stopTimer() {

  if (_start_times.empty())
    return;

  _elapsed_time = omp_get_wtime() - _start_times.back();
  _start_times.pop_back();
}


/**
 * @brief Records a message corresponding to a time for the current split.
 * @details When this method is called it assumes that the Timer has been
 *          stopped and has the current time for the process corresponding
 *          to the message.
 * @param msg a msg corresponding to this time split
 */
void Timer::recordSplit(const char* msg) {

  _timer_splits[msg] += getTime();
}


/** Stop just the innermost interval and accumulate it under its name. */
void Timer::stopAndRecord(const char* msg) {
  if (_start_times.empty())
    return;
  stopTimer();
  recordSplit(msg);
}


/** Print completed stages through the same logger as the transport solver.
 *  Only top-level intervals contribute to the sum. A driver may wrap the
 *  entire run in "Run time" to include work outside the measured stages.
 */
void Timer::printTimerReport(int iterations) {
  struct Stage {
    const char* key;
    const char* label;
    int depth;
  };
  static const Stage stages[] = {
    {"Materials",              "Materials",                     0},
    {"HDF5 creation",          "HDF5 creation",                 1},
    {"HDF5 loading",           "HDF5 loading",                  1},
    {"Geometry",               "Geometry construction",         0},
    {"HexLattice",             "HexLattice and cells",          1},
    {"FSR initialization",     "FSR initialization",            0},
    {"Track Generation Time",  "Track generation",              0},
    {"Track initialization",   "Track initialization",          1},
    {"Track segmentation",     "Track segmentation",            1},
    {"Volume initialization",  "Volume initialization",         0},
    {"FSR volume calculation", "FSR volume calculation",        1},
    {"Geometry checks",        "Geometry checks",               0},
    {"Solver setup",           "Solver setup",                  0},
    {"Total time",             "Total time to solution",        0},
    {"Solver initialization",  "Solver initialization",         1},
    {"Solver FSR volumes",     "FSR volume recalculation",      2},
    {"Eigenvalue iterations",  "Eigenvalue iterations",         1},
    {"Transport Sweep",        "Transport Sweep",               2},
    {"Plotting",               "Plotting",                      0}
  };

  double measured = 0.;
  for (const Stage& stage : stages)
    if (stage.depth == 0)
      measured += getSplit(stage.key);

  const double wall = getSplit("Run time");
  const bool full_run = wall > 0. && wall >= measured;
  const double total = full_run ? wall : measured;
  log_printf(TITLE, "TIMING REPORT");
  log_printf(RESULT, "%-36s %13s %10s", "Stage (indented = included)",
             "Seconds", full_run ? "% of run" : "% measured");

  auto row = [total](const char* label, double seconds, int depth) {
    std::string name(depth * 2, ' ');
    name += label;
    log_printf(RESULT, "%-36s %13.6f %9.3f%%", name.c_str(), seconds,
               total > 0. ? 100. * seconds / total : 0.);
  };

  for (const Stage& stage : stages) {
    auto entry = _timer_splits.find(stage.key);
    if (entry == _timer_splits.end())
      continue;
    int depth = stage.depth;
    if (depth == 2 && !_timer_splits.count("Eigenvalue iterations") &&
        entry->first == "Transport Sweep")
      depth = 1;
    if (entry->first == "Solver FSR volumes" &&
        !_timer_splits.count("Solver initialization"))
      continue;
    row(stage.label, entry->second, depth);
  }
  if (full_run)
    row("Other work", wall - measured, 0);
  log_printf(SEPARATOR, "-");
  row(full_run ? "Total run time" : "Total measured time", total, 0);

  if (iterations > 0 && _timer_splits.count("Eigenvalue iterations"))
    log_printf(RESULT, "Mean iteration time (%d iterations): %.9f sec",
               iterations, getSplit("Eigenvalue iterations") / iterations);
}


/**
 * @brief Returns the time elapsed from startTimer() to stopTimer().
 * @return the elapsed time in seconds
 */
double Timer::getTime() {
  return _elapsed_time;
}


/**
 * @brief Returns the time associated with a particular split.
 * @details If the split does not exist, returns 0.
 * @param msg the message tag for the split
 * @return the time recorded for the split (seconds)
 */
double Timer::getSplit(const char* msg) {

  std::string msg_string = std::string(msg);

  if (_timer_splits.find(msg_string) == _timer_splits.end())
    return 0.0;
  else
    return _timer_splits.at(msg_string);
}


/**
 * @brief Prints the times and messages for each split to the console.
 * @details This method will loop through all of the Timer's splits and print a
 *          formatted message string (80 characters in length) to the console
 *          with the message and the time corresponding to that message.
 */
void Timer::printSplits() {

  std::string curr_msg;
  double curr_split;
  std::map<std::string, double>::iterator iter;

  for (iter = _timer_splits.begin(); iter != _timer_splits.end(); ++iter) {

    std::stringstream formatted_msg;

    curr_msg = (*iter).first;
    curr_split = (*iter).second;

    curr_msg.resize(53, '.');
    formatted_msg << curr_msg;

    log_printf(RESULT, "%s%1.4E sec", formatted_msg.str().c_str(), curr_split);
  }
}


/**
 * @brief Clears the time split for this message and deletes the message's
 *        entry in the Timer's splits log.
 * @param msg the message tag for the split
 */
void Timer::clearSplit(const char* msg) {

  std::string msg_string = std::string(msg);

  if (_timer_splits.find(msg_string) == _timer_splits.end())
    return;
  else
    _timer_splits.erase(msg_string);
}


/**
 * @brief Clears all times split messages from the Timer.
 */
void Timer::clearSplits() {
  _timer_splits.clear();
}


//TODO This function is not really about time, it could be moved elsewhere.
/**
 * @brief Read memory usage file (on a HPC installation), and process it to make
 *        it more readable. Used for profiling.
 * @param vm_usage total use of virtual memory
 * @param resident_set total use of resident memory
 */
void Timer::processMemUsage(double& vm_usage, double& resident_set) {

   vm_usage     = 0.0;
   resident_set = 0.0;

   /* Open file containing memory info */
   std::ifstream stat_stream("/proc/self/stat", std::ios_base::in);

   /* Read in dummy data */
   std::string tmp;
   for (int i=0; i < 22; i++)
     stat_stream >> tmp;

   /* Read in virtual and resident memory */
   unsigned long vsize;
   stat_stream >> vsize;
   long rss;
   stat_stream >> rss;
   stat_stream.close();

   /* Calculate memory usage */
   long page_size_kb = sysconf(_SC_PAGE_SIZE) / 1024;
   vm_usage = (double) vsize / 1024.0 / 1024.0;
   resident_set = rss * page_size_kb / 1024.0;
}


/**
 * @brief Transfer timer data across all domains.
 * @param comm a MPI communicator to transfer data
 */
#ifdef MPIx
void Timer::reduceTimer(MPI_Comm comm) {

  std::map<std::string, double>::iterator iter;
  for (iter = _timer_splits.begin(); iter != _timer_splits.end(); ++iter) {

    /* Collapse timing results down to one value for each category */
    double curr_split = (*iter).second;
    double total_split = 0;
    MPI_Reduce(&curr_split, &total_split, 1, MPI_DOUBLE, MPI_SUM, 0, comm);

    /* On the main node, average over the number of ranks, update result */
    if (fabs(total_split) > FLT_EPSILON) {
      int num_ranks;
      MPI_Comm_size(comm, &num_ranks);
      total_split /= num_ranks;
      (*iter).second = total_split;
    }
  }
}
#endif
