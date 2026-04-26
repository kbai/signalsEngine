/*
 * Engine entry point.
 */

#include "Controller.hpp"
#include <Muse2/Common/CGraph/CGEngine.hpp>
#include <Muse2/Common/Package.hpp>
#include <Muse2/Common/XMLConfig.hpp>

#include <Muse2/Util/Misc.hpp>

#include <boost/program_options.hpp>
#include <log4cxx/basicconfigurator.h>
#include <log4cxx/logmanager.h>
#include <log4cxx/propertyconfigurator.h>
#include <log4cxx/logger.h>
#include <log4cxx/xml/domconfigurator.h>

#include <cstdlib>
#include <csignal>
#include <sys/types.h>

namespace
{
  log4cxx::LoggerPtr g_logger = log4cxx::Logger::getLogger("main");

  std::mutex g_runMutex;

  void configureLoggingOnce()
  {
    static bool configured = false;
    if (configured)
      return;
    configured = true;

    auto resolveConfigPath = [](const char* v) -> std::filesystem::path {
      if (!v || !*v)
        return {};
      std::string s(v);
      if (s.rfind("file://", 0) == 0)
        s.erase(0, std::string("file://").size());
      else if (s.rfind("file:", 0) == 0)
        s.erase(0, std::string("file:").size());
      return std::filesystem::path(s);
    };

    // Prefer explicit env vars.
    std::filesystem::path cfg = resolveConfigPath(std::getenv("MUSE2_LOG4CXX_CONFIG"));
    if (cfg.empty())
      cfg = resolveConfigPath(std::getenv("LOG4CXX_CONFIGURATION"));
    if (cfg.empty())
      cfg = resolveConfigPath(std::getenv("LOG4CXX_CONFIGURATION_FILE"));

    // Fallback to local files.
    if (cfg.empty() && std::filesystem::exists("log4cxx.properties"))
      cfg = "log4cxx.properties";
    if (cfg.empty() && std::filesystem::exists("log4cxx.xml"))
      cfg = "log4cxx.xml";

    try
    {
      log4cxx::LogManager::resetConfiguration();

      if (!cfg.empty())
      {
        const auto ext = cfg.extension().string();
        if (ext == ".xml")
          log4cxx::xml::DOMConfigurator::configure(cfg.string());
        else
          log4cxx::PropertyConfigurator::configure(cfg.string());
      }
      else
      {
        // Last-resort: log to stderr so the app is never completely silent.
        log4cxx::BasicConfigurator::configure();
      }
    }
    catch (const std::exception& ex)
    {
      std::cerr << "log4cxx configuration failed: " << ex.what() << std::endl;
      try
      {
        log4cxx::BasicConfigurator::configure();
      }
      catch (...)
      {
      }
    }
  }

  void onTerminateSignal(int sig, siginfo_t*, void*)
  {
    LOG4CXX_INFO(log4cxx::Logger::getLogger("sig"), "Terminating on signal " << strsignal(sig) << '.');
    g_runMutex.unlock();
  }

  void setupSignalHandlers()
  {
    struct sigaction terminateAction; // NOLINT
    memset(&terminateAction, 0, sizeof(terminateAction));
    sigemptyset(&terminateAction.sa_mask);
    terminateAction.sa_sigaction = &onTerminateSignal; // NOLINT
    terminateAction.sa_flags = SA_SIGINFO;             // NOLINT

    sigaction(SIGINT, &terminateAction, nullptr);
    sigaction(SIGTERM, &terminateAction, nullptr);
    sigaction(SIGUSR1, &terminateAction, nullptr);
    sigaction(SIGUSR2, &terminateAction, nullptr);
  }
} // namespace

void run(int argc, char* argv[])
{
  configureLoggingOnce();
  LOG4CXX_INFO(g_logger, "==================== START ====================");

  LOG4CXX_INFO(g_logger,
      "\n  Version: " << muse2::MUSE2_VERSION_STR << "\n  Build: " << muse2::MUSE2_BUILD_TYPE
                      << "\n  Package path: " << muse2::getPackageDir().string());

  namespace po = boost::program_options;

  po::options_description desc("Options");

  std::string instance, runDateStr, symbolRange;
  std::filesystem::path configFile;
  ::muse2::StartupMode startupMode;

  // clang-format off
  desc.add_options()
      ("help,h", "Show this help")
      ("version,v", "Show version")
      ("config,c", po::value<std::filesystem::path>(&configFile), "Configuration file")
      ("instance,i", po::value<std::string>(&instance), "Instance name")
      ("start,s", po::value<::muse2::StartupMode>(&startupMode)->default_value(::muse2::StartupMode::NEW))
      ("runDate,d", po::value<std::string>(&runDateStr), "Run date")
      ("symbolrange,r", po::value<std::string>(&symbolRange), "Symbol range");
  // clang-format on

  po::variables_map vm;
  po::store(po::parse_command_line(argc, argv, desc), vm);
  po::notify(vm);

  if (vm.count("help"))
  {
    std::cout << "Version: " << muse2::MUSE2_VERSION_STR << " (" << muse2::MUSE2_BUILD_TYPE << ")" << std::endl
              << desc << std::endl;
    return;
  }

  if (vm.count("version"))
  {
    std::cout << "Version: " << muse2::MUSE2_VERSION_STR << " (" << muse2::MUSE2_BUILD_TYPE << ")" << std::endl;
    return;
  }

  if (configFile.empty())
  {
    THROW_CONFIG_EX("Configuration file is not specified.");
  }

  std::optional<::muse2::Date> runDate;

  if (vm.count("runDate"))
  {
    try
    {
      runDate = boost::lexical_cast<::muse2::Date>(runDateStr);
    }
    catch (const boost::bad_lexical_cast&)
    {
      THROW_CONFIG_EX("Invalid run date specified.");
    }
  }

  setupSignalHandlers();

  LOG4CXX_INFO(g_logger, "Configuring from file '" << configFile.string() << "'.");
  ::muse2::XMLConfig config(configFile);

  ::muse2::Controller::setNumaNode(config);

  {
    auto c = std::make_unique<::muse2::Controller>(
        instance, startupMode, config, runDate, symbolRange, [] { g_runMutex.unlock(); });

    // auto configPtr = config.document.RootElement();
    // auto elemPtr = configPtr->FirstChildElement("CGraph");
    // assert(elemPtr);
    // auto cgEngine = std::make_unique<::muse2::cg::CGEngine>(c, *elemPtr);

    c->start();

    g_runMutex.lock();
    g_runMutex.lock();
  }
}

int main(int argc, char* argv[])
 {
  try
  {
    run(argc, argv);
    return 0;
  }
  catch (const std::exception& ex)
  {
    LOG4CXX_FATAL(g_logger, ex.what());
    std::cerr << "Error: " << ex.what() << std::endl;
    return 1;
  }
  catch (...)
  {
    LOG4CXX_FATAL(g_logger, "Unknown error.");
    std::cerr << "Unknown error." << std::endl;
    return 1;
  }
}