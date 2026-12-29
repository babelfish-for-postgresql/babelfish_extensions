include Version.config

EXTENSION = babelfishpg_common
EXTVERSION = $(BBFPGCMN_MAJOR_VERSION).$(BBFPGCMN_MINOR_VERSION).$(BBFPGCMN_MICRO_VERSION)

# Note:
#	Set PREV_EXTVERSION after release, i.e after release of 2.0.0, set PREV_EXTVERSION to 1.0.0
#	babel_upgrade test target should at the top of the src/test/regress/babel_schedule
#		src/test/regress/sql/babel_upgrade.sql should be modified to include the PREV_EXTVERSION to test the upgrade path
#		contrib/babelfishpg_tsql/sql/upgrades/$(EXTENSION)--$(PREV_EXTVERSION).sql should be present to test the upgrade path
PREV_EXTVERSION = 1.0.0
MODULEPATH = $$libdir/$(EXTENSION)-$(BBFPGCMN_MAJOR_VERSION)
MODULE_big = $(EXTENSION)

PG_CFLAGS += -g -Werror -Wfloat-conversion
PG_CFLAGS += -fstack-protector-strong
# GCC 14+ gets -Wmissing-variable-declarations from the server's CFLAGS;
# opt out the same way upstream PostgreSQL does for code not yet clean of it
PG_CFLAGS += $(PERMIT_MISSING_VARIABLE_DECLARATIONS)
ifdef PREV_EXTVERSION
DATA = sql/$(EXTENSION)--$(PREV_EXTVERSION).sql
endif

DATA_built = \
    $(EXTENSION).control \
    sql/$(EXTENSION)--$(EXTVERSION).sql

PG_CPPFLAGS += -I$(PG_SRC)

OBJS  = src/babelfishpg_common.o
OBJS += src/varchar.o
OBJS += src/bit.o
OBJS += src/instr.o
OBJS += src/typecode.o
OBJS += src/numeric.o
OBJS += src/varbinary.o
OBJS += src/uniqueidentifier.o
OBJS += src/datetime.o
OBJS += src/datetime2.o
OBJS += src/smalldatetime.o
OBJS += src/spatialtypes.o
OBJS += src/datetimeoffset.o
OBJS += src/sqlvariant.o
OBJS += src/coerce.o
OBJS += src/collation.o
OBJS += src/encoding/encoding_utils.o
OBJS += src/encoding/mb/conv.o
OBJS += src/encoding/mb/conversion_procs/utf8_and_big5/utf8_and_big5.o
OBJS += src/encoding/mb/conversion_procs/utf8_and_gbk/utf8_and_gbk.o
OBJS += src/encoding/mb/conversion_procs/utf8_and_sjis/utf8_and_sjis.o
OBJS += src/encoding/mb/conversion_procs/utf8_and_uhc/utf8_and_uhc.o
OBJS += src/encoding/mb/conversion_procs/utf8_and_win/utf8_and_win.o
OBJS += src/geo.o 
OBJS += src/geo_parser.o

PGXS := $(shell $(PG_CONFIG) --pgxs)
include $(PGXS)

MODULEPATH = $$libdir/$(EXTENSION)-$(BBFPGCMN_MAJOR_VERSION)

UPGRADES = $(patsubst sql/upgrades/babelfishpg_common--%.sql,sql/babelfishpg_common--%.sql,$(wildcard sql/upgrades/babelfishpg_common--*.sql))
GENERATED_UPGRADES = \
    sql/$(EXTENSION)--3.2.0--3.3.0.sql \
    sql/$(EXTENSION)--3.3.0--4.0.0.sql \
    sql/$(EXTENSION)--3.3.0--3.4.0.sql \
    sql/$(EXTENSION)--4.0.0--4.1.0.sql \
    sql/$(EXTENSION)--4.1.0--4.2.0.sql \
    sql/$(EXTENSION)--4.2.0--4.3.0.sql \
    sql/$(EXTENSION)--4.3.0--4.4.0.sql \
    sql/$(EXTENSION)--4.4.0--5.0.0.sql \
    sql/$(EXTENSION)--5.0.0--5.1.0.sql \
    sql/$(EXTENSION)--5.1.0--5.2.0.sql \
    sql/$(EXTENSION)--5.2.0--5.3.0.sql \
    sql/$(EXTENSION)--5.3.0--5.4.0.sql \
    sql/$(EXTENSION)--5.4.0--5.5.0.sql \
    sql/$(EXTENSION)--5.5.0--6.0.0.sql \
    sql/$(EXTENSION)--6.0.0--6.1.0.sql \
    sql/$(EXTENSION)--6.1.0--6.2.0.sql \
    sql/$(EXTENSION)--6.2.0--6.3.0.sql \
    sql/$(EXTENSION)--6.3.0--6.4.0.sql \
    sql/$(EXTENSION)--6.4.0--7.0.0.sql \
    sql/$(EXTENSION)--7.0.0--7.1.0.sql \
    sql/$(EXTENSION)--7.1.0--7.2.0.sql

ifdef PREV_EXTVERSION
DATA = sql/$(EXTENSION)--$(PREV_EXTVERSION).sql
endif

DATA_built = \
    $(EXTENSION).control \
    sql/$(EXTENSION)--$(EXTVERSION).sql $(UPGRADES) \
    $(GENERATED_UPGRADES)

#include ../Makefile.common

# Get Postgres version, as well as major (9.4, etc) version. Remove '.' from MAJORVER.
VERSION 	 = $(shell $(PG_CONFIG) --version | awk '{print $$2}' | sed -e 's/devel$$//')
MAJORVER 	 = $(shell echo $(VERSION) | sed 's/[^0-9.].*$$//' | cut -d . -f1,2 | tr -d .)

# Function for testing a condition
test		 = $(shell test $(1) $(2) $(3) && echo yes || echo no)

GE91		 = $(call test, $(MAJORVER), -ge, 91)

PGXS := $(shell $(PG_CONFIG) --pgxs)

# Generated files to remove on 'make clean' so they are always
# regenerated with the current tool versions (flex, bison, perl).
EXTRA_CLEAN += src/geo_scan.c src/geo_parser.c

src/geo_parser.o: src/geo_scan.c src/geo_data.h
src/geo.o: src/geo_scan.c src/geo_parser.c src/geo_data.h
distprep: src/geo_scan.c src/geo_parser.c

include $(PGXS)

ifeq ($(GE91),yes)
all: sql/$(EXTENSION)--$(EXTVERSION).sql $(UPGRADES)
all: $(GENERATED_UPGRADES)
endif

$(EXTENSION).control: $(EXTENSION).control.in
	cat $< \
		| sed -e 's|@EXTVERSION@|$(EXTVERSION)|g' \
		| sed -e 's|@EXTENSION@|$(EXTENSION)|g' \
		| sed -e 's|@MODULEPATH@|$(MODULEPATH)|g' \
		> $@

FLAG_TO_CHECK := -DENABLE_SPATIAL_TYPES

# Check if the flag is present in PG_CPPFLAGS
ifeq (,$(filter $(FLAG_TO_CHECK),$(PG_CPPFLAGS)))
# The flag is not present then build the .in file not including the spatial type files
    sql/$(EXTENSION)--$(EXTVERSION).sql: sql/$(EXTENSION).in
		cpp -Werror $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--3.2.0--3.3.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=3.2.0 -D CUR_VERSION=3.3.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--3.3.0--4.0.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=3.3.0 -D CUR_VERSION=4.0.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--3.3.0--3.4.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=3.3.0 -D CUR_VERSION=3.4.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--4.0.0--4.1.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=4.0.0 -D CUR_VERSION=4.1.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--4.1.0--4.2.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=4.1.0 -D CUR_VERSION=4.2.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--4.2.0--4.3.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=4.2.0 -D CUR_VERSION=4.3.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--4.3.0--4.4.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=4.3.0 -D CUR_VERSION=4.4.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--4.4.0--5.0.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=4.4.0 -D CUR_VERSION=5.0.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--5.0.0--5.1.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=5.0.0 -D CUR_VERSION=5.1.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--5.1.0--5.2.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=5.1.0 -D CUR_VERSION=5.2.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--5.2.0--5.3.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=5.2.0 -D CUR_VERSION=5.3.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--5.3.0--5.4.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=5.3.0 -D CUR_VERSION=5.4.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--5.4.0--5.5.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=5.4.0 -D CUR_VERSION=5.5.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--5.5.0--6.0.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=5.5.0 -D CUR_VERSION=6.0.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--6.0.0--6.1.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=6.0.0 -D CUR_VERSION=6.1.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--6.1.0--6.2.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=6.1.0 -D CUR_VERSION=6.2.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--6.2.0--6.3.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=6.2.0 -D CUR_VERSION=6.3.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--6.3.0--6.4.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=6.3.0 -D CUR_VERSION=6.4.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--6.4.0--7.0.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=6.4.0 -D CUR_VERSION=7.0.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--7.0.0--7.1.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=7.0.0 -D CUR_VERSION=7.1.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--7.1.0--7.2.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D PREV_VERSION=7.1.0 -D CUR_VERSION=7.2.0 $< | sed 's/^# /-- /g' > $@
else
# The flag is present build the .in file including the spatial type files
    sql/$(EXTENSION)--$(EXTVERSION).sql: sql/$(EXTENSION).in
		cpp -Werror -D ENABLE_SPATIAL_TYPES=1 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--3.2.0--3.3.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=3.2.0 -D CUR_VERSION=3.3.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--3.3.0--4.0.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=3.3.0 -D CUR_VERSION=4.0.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--3.3.0--3.4.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=3.3.0 -D CUR_VERSION=3.4.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--4.0.0--4.1.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=4.0.0 -D CUR_VERSION=4.1.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--4.1.0--4.2.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=4.1.0 -D CUR_VERSION=4.2.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--4.2.0--4.3.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=4.2.0 -D CUR_VERSION=4.3.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--4.3.0--4.4.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=4.3.0 -D CUR_VERSION=4.4.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--4.4.0--5.0.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=4.4.0 -D CUR_VERSION=5.0.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--5.0.0--5.1.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=5.0.0 -D CUR_VERSION=5.1.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--5.1.0--5.2.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=5.1.0 -D CUR_VERSION=5.2.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--5.2.0--5.3.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=5.2.0 -D CUR_VERSION=5.3.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--5.3.0--5.4.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=5.3.0 -D CUR_VERSION=5.4.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--5.4.0--5.5.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=5.4.0 -D CUR_VERSION=5.5.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--5.5.0--6.0.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=5.5.0 -D CUR_VERSION=6.0.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--6.0.0--6.1.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=6.0.0 -D CUR_VERSION=6.1.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--6.1.0--6.2.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=6.1.0 -D CUR_VERSION=6.2.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--6.2.0--6.3.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=6.2.0 -D CUR_VERSION=6.3.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--6.3.0--6.4.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=6.3.0 -D CUR_VERSION=6.4.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--6.4.0--7.0.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=6.4.0 -D CUR_VERSION=7.0.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--7.0.0--7.1.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=7.0.0 -D CUR_VERSION=7.1.0 $< | sed 's/^# /-- /g' > $@

    sql/$(EXTENSION)--7.1.0--7.2.0.sql: sql/upgrades/babelfishpg_upgrades.in
		cpp -D ENABLE_SPATIAL_TYPES=1 -D PREV_VERSION=7.1.0 -D CUR_VERSION=7.2.0 $< | sed 's/^# /-- /g' > $@
endif

sql/babelfishpg_common--%.sql: sql/upgrades/babelfishpg_common--%.sql
	cp $< $@


CFLAGS = `$(PG_CONFIG) --includedir-server`

$(recurse)
