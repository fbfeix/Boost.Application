// -----------------------------------------------------------------------------
// simple_application.cpp : examples that show how use
// Boost.Application to make a simplest interactive (terminal) application
//
// Note 1: The Boost.Application (Aspects v4) and this sample are in
//         development process.
// -----------------------------------------------------------------------------

// Copyright 2011-2013 Renato Tegon Forti
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//

// -----------------------------------------------------------------------------

// To call "stop" on POSIX, use:
//
// kill -2 <PID>
// kill -INT <PID>

// output sample on windows service (log.txt)
//
// Start Log...
// -----------------------------
// ---------- Arg List ---------
// -----------------------------
// simple_server_application
// -----------------------------
// running...
// running...
// running...
// [...]
// Pause my application...
// paused...
// paused...
// paused...
// [...]
// Resume my application...
// running...
// running...
// running...
// [...]
// Stoping my application...
//

#define BOOST_APPLICATION_FEATURE_NS_SELECT_BOOST
// #define BOOST_APPLICATION_FEATURE_NS_SELECT_STD

#include <iostream>
#include <fstream>
#include <array>
#include <cstdint>
#include <string_view>

// <boost/application.hpp> pulls in neither Program_options nor the update
// header. This file names both. load(program_options_config) is the only
// reason Program_options is compiled. application_sha256 is the digest
// chosen while this file is compiled: a crypto header included above it
// would select that library, and this file includes none.
#include <boost/application.hpp>
#include <boost/application/aspects/program_options.hpp>
#include <boost/application/aspects/update.hpp>
#include <boost/filesystem/operations.hpp>

// provide setup example for windows service
#if defined(BOOST_WINDOWS_API)
#   include "setup/windows/setup/service_setup.hpp"
#endif

namespace po = boost::program_options;
using namespace boost;

// my application code

BOOST_APPLICATION_FEATURE_SELECT

class myapp
{

public:

   myapp(application::context& context)
      : context_(context)
   {
   }

   void worker()
   {
      // my application behaviour

      // dump args

      std::vector<std::string> arg_vector =
         context_.find<application::args>()->arg_vector();

      my_log_file_ << "-----------------------------" << std::endl;
      my_log_file_ << "---------- Arg List ---------" << std::endl;
      my_log_file_ << "-----------------------------" << std::endl;

      // only print args on screen
      for(std::vector<std::string>::iterator it = arg_vector.begin();
         it != arg_vector.end(); ++it) {
         my_log_file_ << *it << std::endl;
      }

      my_log_file_ << "-----------------------------" << std::endl;

      // run logic

      application::csbl::shared_ptr<application::status> st =
         context_.find<application::status>();

      int count = 0;
      while(st->state() != application::status::stopped)
      {
         boost::this_thread::sleep(boost::posix_time::seconds(1));

         if(st->state() == application::status::paused)
            my_log_file_ << count++ << ", paused..." << std::endl;
         else
            my_log_file_ << count++ << ", running..." << std::endl;
      }
   }

   // param
   int operator()()
   {
      std::string logfile
         = context_.find<application::path>()->executable_path().string() + "/log.txt";

      const application::csbl::shared_ptr<application::configuration> config =
         context_.find<application::configuration>();
      if (config) {
         const std::optional<std::string> custom = config->find("log");
         if (custom) {
            logfile = *custom;
         }
      }

      my_log_file_.open(logfile.c_str());
      my_log_file_ << "Start Log..." << std::endl;

      const auto digest = application::application_sha256(
         std::string_view("simple_server_application"));
      static constexpr char hex[] = "0123456789abcdef";
      my_log_file_ << "build ";
      for (const std::uint8_t byte : digest) {
         my_log_file_ << hex[byte >> 4] << hex[byte & 0x0f];
      }
      my_log_file_ << std::endl;

      // launch a work thread
      application::csbl::thread thread(&myapp::worker, this);

      context_.find<application::wait_for_termination_request>()->wait();

      // to run direct
      // worker(&context);

      return 0;
   }

   // windows/posix

   bool stop()
   {
      my_log_file_ << "Stoping my application..." << std::endl;
      my_log_file_.close();

      return true; // return true to stop, false to ignore
   }

   // windows specific (ignored on posix)

   bool pause()
   {
      my_log_file_ << "Pause my application..." << std::endl;
      return true; // return true to pause, false to ignore
   }

   bool resume()
   {
      my_log_file_ << "Resume my application..." << std::endl;
      return true; // return true to resume, false to ignore
   }

private:

   std::ofstream my_log_file_;

   application::context& context_;

};

// my setup code for windows service

bool setup(application::context& context)
{
   strict_lock<application::aspect_map> guard(context);

   application::csbl::shared_ptr<application::args> myargs
      = context.find<application::args>(guard);

   po::options_description install("server options");
   install.add_options()
      ("help", "produce a help message")
      ("log", po::value<std::string>(), "log file");

// provide setup for windows service
#if defined(BOOST_WINDOWS_API)
#if !defined(__MINGW32__)
   application::csbl::shared_ptr<application::path> mypath
      = context.find<application::path>(guard);

   install.add_options()
      (",i", "install service")
      (",u", "unistall service")
      ("name", po::value<std::string>()->default_value(mypath->executable_name().stem().string()), "service name")
      ("display", po::value<std::string>()->default_value(""), "service display name (optional, installation only)")
      ("description", po::value<std::string>()->default_value(""), "service description (optional, installation only)")
      ;
#endif
#endif

   po::variables_map vm;
   application::load(application::program_options_config{}, *myargs, install, vm);

   if (vm.count("help"))
   {
      std::cout << install << std::endl;
      return true;
   }

   if (vm.count("log"))
   {
      boost::filesystem::path log(vm["log"].as<std::string>());
      if (log.is_relative()) {
         log = boost::filesystem::absolute(log);
      }
      application::csbl::shared_ptr<application::configuration> stored =
         application::csbl::make_shared<application::configuration>();
      stored->set("log", log.string());
      context.insert<application::configuration>(stored, guard);
   }

#if defined(BOOST_WINDOWS_API)
#if !defined(__MINGW32__)
   boost::filesystem::path executable_path_name = mypath->executable_path_name();
   boost::system::error_code ec;

      if (vm.count("-i"))
      {
         application::example::install_windows_service(
         application::setup_arg(vm["name"].as<std::string>()),
         application::setup_arg(vm["display"].as<std::string>()),
         application::setup_arg(vm["description"].as<std::string>()),
         application::setup_arg(executable_path_name)).install(ec);

         std::cout << ec.message() << std::endl;

         return true;
      }

      if (vm.count("-u"))
      {
         application::example::uninstall_windows_service(
            application::setup_arg(vm["name"].as<std::string>()),
            application::setup_arg(executable_path_name)).uninstall(ec);

         std::cout << ec.message() << std::endl;

         return true;
      }

#endif
#endif

   return false;
}
// main

int main(int argc, char *argv[])
{

   application::context app_context;
   myapp app(app_context);

   // my server aspects

   app_context.insert<application::args>(
      application::csbl::make_shared<application::args>(argc, argv));

   // add termination handler

   application::handler<>::callback termination_callback
      = boost::bind(&myapp::stop, &app);

   app_context.insert<application::termination_handler>(
      application::csbl::make_shared<application::termination_handler_default_behaviour>(termination_callback));

   // To  "pause/resume" works, is required to add the 2 handlers.

#if defined(BOOST_WINDOWS_API)

   // windows only : add pause handler

   application::handler<>::callback pause_callback
      = boost::bind(&myapp::pause, &app);

   app_context.insert<application::pause_handler>(
      application::csbl::make_shared<application::pause_handler_default_behaviour>(pause_callback));

   // windows only : add resume handler

   application::handler<>::callback resume_callback
      = boost::bind(&myapp::resume, &app);

   app_context.insert<application::resume_handler>(
      application::csbl::make_shared<application::resume_handler_default_behaviour>(resume_callback));

#endif

   // check if we need setup

   if(setup(app_context))
   {
      std::cout << "[I] Setup changed the current configuration." << std::endl;
      return 0;
   }

   // my server instantiation

   boost::system::error_code ec;
   int result = application::launch<application::server>(app, app_context, ec);

   if(ec)
   {
      std::cout << "[E] " << ec.message()
         << " <" << ec.value() << "> " << std::endl;
   }

   return result;
}
