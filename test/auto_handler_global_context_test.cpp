// Copyright 2011-2014 Renato Tegon Forti
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt
// or copy at http://www.boost.org/LICENSE_1_0.txt)

// For more information, see http://www.boost.org

#define BOOST_APPLICATION_FEATURE_NS_SELECT_BOOST

#include <iostream>
#include <boost/application.hpp>
#define BOOST_TEST_MODULE AutoHandlerGlobalContext
#include <boost/test/unit_test.hpp>
#if defined(BOOST_POSIX_API)
#include "daemon_child.hpp"
#endif

using namespace boost;

inline application::global_context_ptr this_application() {
   return application::global_context::get();
}

class myapp
{
public:

   myapp(application::context& context)
      : context_(context) {
   }

   int operator()() {
      return 42;
   }

   bool stop() {
      return true; // return true to stop, false to ignore
   }

   bool pause() {
      return true; // return true to pause, false to ignore
   }

   bool resume() {
      return true; // return true to resume, false to ignore
   }

private:

   application::context& context_;

};

BOOST_AUTO_TEST_CASE(auto_handler_global_context)
{   
   const auto launch_server = [] {
      system::error_code ec;
      application::global_context_ptr app_context = application::global_context::create(ec);
      if(ec) return 1;

      int ret = 0;
      {
         application::auto_handler<myapp> app(app_context);
         ret = application::launch<application::server>(app, app_context, ec);
         if(ec) return 2;
      }

      application::global_context::destroy(ec);
      return ec ? 3 : ret;
   };

#if defined(BOOST_POSIX_API)
   BOOST_CHECK_EQUAL(result_from_daemon(launch_server), 42);
#else
   BOOST_CHECK_EQUAL(launch_server(), 42);
#endif

}



