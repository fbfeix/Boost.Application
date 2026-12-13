// reload_handler.hpp  -------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2011-2014 Renato Tegon Forti
// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// -----------------------------------------------------------------------------

#ifndef BOOST_APPLICATION_ASPECT_RELOAD_HANDLER_HPP
#define BOOST_APPLICATION_ASPECT_RELOAD_HANDLER_HPP

#include <boost/application/config.hpp>
#include <boost/application/handler.hpp>

namespace boost { namespace application {

   class reload_handler : public handler<>
   {
   public:
      reload_handler(const callback& cb)
         : handler<>(cb) {}
   };

   class reload_handler_default_behaviour : public reload_handler
   {
   public:
      reload_handler_default_behaviour(const callback& cb)
         : reload_handler(cb) {}
   };

}} // boost::application

#endif
