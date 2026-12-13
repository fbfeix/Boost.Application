// described_config.hpp ------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// A config class is one marked with BOOST_DESCRIBE_STRUCT. This header pulls
// in neither PropertyTree nor Boost.JSON.

#ifndef BOOST_APPLICATION_DESCRIBED_CONFIG_HPP
#define BOOST_APPLICATION_DESCRIBED_CONFIG_HPP

#include <boost/describe/members.hpp>

namespace boost { namespace application { namespace detail {

   template <typename T>
   using is_described_config = describe::has_describe_members<T>;

}}} // boost::application::detail

#endif
