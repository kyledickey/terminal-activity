#include "sample.hpp"

#include <net/if.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace terminal_activity {
namespace {

void read_cpu(Snapshot& s) {
  std::ifstream stat("/proc/stat");
  for (std::string line; std::getline(stat, line);) {
    std::istringstream row(line);
    std::string key;
    row >> key;
    if (key == "btime") row >> s.boot_time;
    if (!key.starts_with("cpu") || key == "cpu") continue;
    uint64_t user, nice, system, idle, wait, irq, softirq, steal;
    if (!(row >> user >> nice >> system >> idle >> wait >> irq >> softirq >> steal)) continue;
    // Guest time is already included in user/nice. Keep the low 32 bits for the model's wrap arithmetic.
    Core c;
    c.user = user;
    c.nice = nice;
    c.system = system + irq + softirq + steal;
    c.idle = idle + wait;
    s.cores.push_back(c);
  }
  s.logical_cpus = s.cores.size();
  std::ifstream info("/proc/cpuinfo");
  for (std::string line; std::getline(info, line);) {
    if (!line.starts_with("model name") && !line.starts_with("Hardware")) continue;
    auto colon = line.find(':');
    if (colon == line.npos) continue;
    auto first = line.find_first_not_of(" \t", colon + 1);
    if (first != line.npos) {
      s.cpu_model = line.substr(first);
      break;
    }
  }
  std::ifstream("/proc/uptime") >> s.uptime_s;
  std::ifstream("/proc/loadavg") >> s.load1;
}

void read_memory(Memory& m) {
  std::ifstream info("/proc/meminfo");
  uint64_t available = 0, swap_free = 0;
  for (std::string line; std::getline(info, line);) {
    std::istringstream row(line);
    std::string key;
    uint64_t kb;
    if (!(row >> key >> kb)) continue;
    if (key == "MemTotal:") m.total = kb * 1024;
    if (key == "MemAvailable:") available = kb * 1024;
    if (key == "MemFree:") m.free = kb * 1024;
    if (key == "SwapTotal:") m.swap_total = kb * 1024;
    if (key == "SwapFree:") swap_free = kb * 1024;
  }
  available = std::min(m.total, std::max(m.free, available));
  m.used = m.total - available;
  // The shared memory grid partitions RAM into used, reclaimable and free on Linux.
  m.app = m.used;
  m.cached = available - std::min(available, m.free);
  m.swap_used = m.swap_total - std::min(m.swap_total, swap_free);

  std::ifstream vm("/proc/vmstat");
  const long page_kb = sysconf(_SC_PAGESIZE) / 1024;
  std::string key;
  uint64_t value;
  while (vm >> key >> value) {
    if (key == "pgfault") m.faults = value;
    if (key == "pgpgin" && page_kb > 0) m.pageins = value / page_kb;
    if (key == "pgpgout" && page_kb > 0) m.pageouts = value / page_kb;
  }
}

void read_interfaces(Snapshot& s) {
  std::ifstream dev("/proc/net/dev");
  for (std::string line; std::getline(dev, line);) {
    auto colon = line.rfind(':');
    if (colon == line.npos) continue;
    Interface f;
    std::istringstream(line.substr(0, colon)) >> f.name;
    if (f.name.empty() || f.name == "lo") continue;
    std::istringstream row(line.substr(colon + 1));
    uint64_t ignored;
    row >> f.in_bytes;
    for (int i = 0; i < 7; ++i) row >> ignored;
    if (!(row >> f.out_bytes)) continue;
    unsigned flags;
    std::ifstream state("/sys/class/net/" + f.name + "/flags");
    f.up = !(state >> std::hex >> flags) || (flags & IFF_UP);
    s.interfaces.push_back(std::move(f));
  }
}

void read_processes(Snapshot& s) {
  const long hz = sysconf(_SC_CLK_TCK);
  if (hz <= 0) return;
  std::error_code ec;
  for (std::filesystem::directory_iterator it("/proc", ec), end; !ec && it != end; it.increment(ec)) {
    const auto& path = it->path();
    if (path.filename().string().find_first_not_of("0123456789") != std::string::npos) continue;
    std::string stat;
    std::getline(std::ifstream(path / "stat"), stat, '\0');
    // comm can contain spaces, newlines and closing parentheses.
    auto open = stat.find('('), close = stat.rfind(')');
    Process p;
    if (close == stat.npos || open >= close || !(std::istringstream(stat) >> p.pid)) continue;
    std::istringstream fields(stat.substr(close + 1));
    std::string skip;
    uint64_t user, system;
    fields >> skip >> p.ppid;
    for (int i = 5; i <= 13; ++i) fields >> skip;
    fields >> user >> system;
    for (int i = 16; i <= 21; ++i) fields >> skip;
    if (!(fields >> p.started)) continue;
    p.cpu_ns = static_cast<uint64_t>((user + system) * (1e9 / hz));
    p.counters = true;

    std::ifstream status(path / "status");
    for (std::string line; std::getline(status, line);) {
      if (!line.starts_with("VmRSS:")) continue;
      uint64_t kb;
      if (std::istringstream(line.substr(6)) >> kb) p.footprint = p.resident = kb * 1024;
      break;
    }
    std::ifstream io(path / "io");
    std::string key;
    uint64_t bytes;
    while (io >> key >> bytes) {
      if (key == "read_bytes:") p.disk_read = bytes;
      if (key == "write_bytes:") {
        p.disk_written = bytes;
        p.has_disk = true;
      }
    }
    std::string arg;
    std::getline(std::ifstream(path / "cmdline"), arg, '\0');
    p.name = arg.substr(arg.rfind('/') + 1);
    if (p.name.empty() || p.name.find_first_of(" \t") != p.name.npos)
      p.name = stat.substr(open + 1, close - open - 1);
    for (char& c : p.name)
      if (static_cast<unsigned char>(c) < 32 || c == 127) c = '?';
    s.processes.push_back(std::move(p));
  }
}

}  // namespace

Snapshot sample(bool network) {
  Snapshot s;
  s.at = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  s.network_enabled = network;
  read_cpu(s);
  read_memory(s.memory);
  read_interfaces(s);
  read_processes(s);
  s.temperatures = read_temperatures();
  return s;
}

}  // namespace terminal_activity
