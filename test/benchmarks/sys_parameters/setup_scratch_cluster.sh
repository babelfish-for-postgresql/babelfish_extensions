#!/usr/bin/env bash
# Create a throwaway Babelfish cluster for the sys.parameters benchmark.
#
# The benchmark creates thousands of routines, so do not run it on a server
# that other tests use. This script initializes a new data directory with the
# same steps as dev-tools.sh init_db and test/JDBC/init.sh (multi-db mode,
# jdbc_user as the Babelfish owner), but listens on localhost only and on the
# ports given here.
#
# Usage:
#   setup_scratch_cluster.sh PREFIX DATADIR PG_PORT TDS_PORT
#     PREFIX   PostgreSQL install with the Babelfish extensions (bin/, lib/, share/)
#     DATADIR  new data directory; must not exist
#
# Example:
#   ./setup_scratch_cluster.sh /tmp/bbf_t41/pg /tmp/bbf_bench/data 5498 14338
#
# Stop the server with:  PREFIX/bin/pg_ctl -D DATADIR stop
set -euo pipefail

if [[ $# -ne 4 ]]; then
    sed -n '2,18p' "$0"
    exit 2
fi

PREFIX=$1
DATADIR=$2
PG_PORT=$3
TDS_PORT=$4

if [[ -e "$DATADIR" ]]; then
    echo "error: $DATADIR already exists; choose a new data directory" >&2
    exit 1
fi
for port in "$PG_PORT" "$TDS_PORT"; do
    if ss -ltn "( sport = :$port )" | grep -q LISTEN; then
        echo "error: port $port is already in use" >&2
        exit 1
    fi
done

SOCKDIR=$(dirname "$DATADIR")
mkdir -p "$SOCKDIR"

"$PREFIX/bin/initdb" -D "$DATADIR" --locale=C --encoding=UTF8 > "$SOCKDIR/initdb.log"

cat >> "$DATADIR/postgresql.conf" <<EOF

# sys.parameters benchmark (setup_scratch_cluster.sh)
listen_addresses = 'localhost'
port = $PG_PORT
unix_socket_directories = '$SOCKDIR'
shared_preload_libraries = 'babelfishpg_tds'
babelfishpg_tds.listen_addresses = 'localhost'
babelfishpg_tds.port = $TDS_PORT
EOF

"$PREFIX/bin/pg_ctl" -D "$DATADIR" -l "$SOCKDIR/logfile" start -w

"$PREFIX/bin/psql" -h "$SOCKDIR" -p "$PG_PORT" -U "$USER" -d postgres -v ON_ERROR_STOP=1 -q <<'EOF'
CREATE USER jdbc_user WITH SUPERUSER CREATEDB CREATEROLE PASSWORD '12345678' INHERIT;
CREATE DATABASE babelfish_db OWNER jdbc_user;
\c babelfish_db
CREATE EXTENSION IF NOT EXISTS "babelfishpg_tds" CASCADE;
GRANT ALL ON SCHEMA sys to jdbc_user;
ALTER USER jdbc_user CREATEDB;
ALTER SYSTEM SET babelfishpg_tsql.database_name = 'babelfish_db';
ALTER SYSTEM SET babelfishpg_tsql.migration_mode = 'multi-db';
SELECT pg_reload_conf();
\c babelfish_db
CALL sys.initialize_babelfish('jdbc_user');
EOF

echo "ready: psql -h $SOCKDIR -p $PG_PORT -U jdbc_user -d babelfish_db"
echo "       sqlcmd -N o -C -S 127.0.0.1,$TDS_PORT -U jdbc_user -P 12345678"
