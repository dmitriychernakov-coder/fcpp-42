cmake_minimum_required(VERSION 3.20)
project(SearchEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

set(LOCAL_BOOST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../boost_1_92_0")
if(EXISTS "${LOCAL_BOOST_DIR}")
    set(BOOST_INCLUDE_DIR "${LOCAL_BOOST_DIR}")
else()
    find_path(BOOST_INCLUDE_DIR boost/beast.hpp
        PATHS "/usr/local/include" "/opt/homebrew/include" "/usr/include"
        REQUIRED
    )
endif()


find_library(BOOST_LOCALE_LIB
    NAMES boost_locale boost_locale-mt
    PATHS "${LOCAL_BOOST_DIR}/stage/lib" "/usr/local/lib" "/opt/homebrew/lib"
    REQUIRED
)

find_path(PQXX_INCLUDE_DIR pqxx/pqxx
    PATHS "/usr/local/include" "/opt/homebrew/include"
    REQUIRED
)

find_library(PQXX_LIB pqxx
    PATHS "/usr/local/lib" "/opt/homebrew/lib"
    REQUIRED
)

find_path(PQ_INCLUDE_DIR libpq-fe.h
    PATHS "/usr/local/opt/libpq/include" "/opt/homebrew/opt/libpq/include" "/usr/local/include"
    REQUIRED
)
find_library(PQ_LIB pq
    PATHS "/usr/local/opt/libpq/lib" "/opt/homebrew/opt/libpq/lib" "/usr/local/lib"
    REQUIRED
)

find_package(OpenSSL REQUIRED)

find_package(Threads REQUIRED)

add_library(base STATIC
    base/config.cpp
    base/db.cpp
)
target_include_directories(base PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/base"
    "${BOOST_INCLUDE_DIR}"
    "${PQXX_INCLUDE_DIR}"
    "${PQ_INCLUDE_DIR}"
)
target_link_libraries(base PUBLIC
    "${BOOST_LOCALE_LIB}"
    "${PQXX_LIB}"
    "${PQ_LIB}"
)

add_executable(spider
    spider/spider.cpp
    spider/indexer.cpp
    spider/http_client.cpp
    spider/crawler.cpp
)
target_include_directories(spider PRIVATE
    ${OPENSSL_INCLUDE_DIR}
)
target_link_libraries(spider PRIVATE
    base
    OpenSSL::SSL
    OpenSSL::Crypto
    Threads::Threads
)

add_executable(search_server
    search_server/main.cpp
    search_server/http_server.cpp
)
target_link_libraries(search_server PRIVATE
    base
    Threads::Threads
)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/config.ini ${CMAKE_CURRENT_BINARY_DIR}/config.ini COPYONLY)



