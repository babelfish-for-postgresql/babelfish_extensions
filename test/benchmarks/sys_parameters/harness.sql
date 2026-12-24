-- Timing and memory helpers for the sys.parameters benchmark (psql, database babelfish_db).
--
-- bbf_bench.results keeps every measured iteration. It is a PostgreSQL schema
-- outside any T-SQL database, so it survives when the benchmark drops and
-- recreates the T-SQL database bbfbench between corpus sizes.
--
-- The helper functions are created in bbfbench_dbo (the dbo schema of
-- bbfbench) so that T-SQL sessions in bbfbench call them as dbo.<name>. They
-- run in the caller's T-SQL session, so the current Babelfish database and
-- current user that sys.all_parameters and sys.parameters depend on are those
-- of that session. The helpers keep the session's search_path, because
-- sys.types (read by both implementations) lists only the types whose schema is
-- on the search_path. With sys on the path, some pg_catalog operators are
-- ambiguous (for example numeric * integer), so the helpers cast to exact
-- operand types. Queries passed to the helpers are PostgreSQL SQL, so they name the copies of
-- the legacy objects bbfbench_dbo.<name>.

CREATE SCHEMA IF NOT EXISTS bbf_bench;

CREATE TABLE IF NOT EXISTS bbf_bench.results (
    n_routines  int     NOT NULL,   -- corpus size of the run
    scenario    text    NOT NULL,
    impl        text    NOT NULL,   -- 'new' or 'legacy' (or a variant name)
    iter        int     NOT NULL,
    elapsed_us  bigint  NOT NULL,
    nrows       bigint
);

CREATE TABLE IF NOT EXISTS bbf_bench.memory (
    n_routines      int     NOT NULL,
    scenario        text    NOT NULL,
    impl            text    NOT NULL,
    nrows           bigint,
    ctx_end_bytes   bigint,  -- sum(total_bytes) of all memory contexts at the end of the scan
    ctx_base_bytes  bigint,  -- same, in the same session before the scan
    portal_end_bytes  bigint,  -- same, TopPortalContext subtree only (executor state)
    portal_base_bytes bigint,
    cache_end_bytes   bigint,  -- same, CacheMemoryContext subtree only (catalog caches)
    cache_base_bytes  bigint,
    hwm_kb          bigint,  -- VmHWM after the scan (peak RSS of the backend)
    shmem_kb        bigint,  -- RssShmem after the scan
    file_kb         bigint,  -- RssFile after the scan
    base_hwm_kb     bigint,  -- VmHWM before the scan
    base_shmem_kb   bigint,
    base_file_kb    bigint
);

CREATE OR REPLACE FUNCTION bbfbench_dbo.bbf_now_us() RETURNS bigint
VOLATILE LANGUAGE sql
AS $$ SELECT (extract(epoch FROM pg_catalog.clock_timestamp()) * 1000000::numeric)::bigint $$;

CREATE OR REPLACE FUNCTION bbfbench_dbo.bbf_record(p_n int, p_scenario text, p_impl text,
                                                  p_iter int, p_us bigint)
RETURNS int VOLATILE LANGUAGE sql
AS $$
    INSERT INTO bbf_bench.results VALUES (p_n, p_scenario, p_impl, p_iter, p_us, NULL);
    SELECT 1;
$$;

-- Run p_sql p_warmup + p_iters times, fetching every row (so every column of
-- every row is computed), and record the elapsed time of the last p_iters runs.
CREATE OR REPLACE FUNCTION bbfbench_dbo.bbf_time_query(p_n int, p_scenario text, p_impl text,
                                                      p_sql text, p_iters int, p_warmup int)
RETURNS bigint VOLATILE LANGUAGE plpgsql
AS $$
DECLARE
    r       record;
    cnt     bigint;
    t0      timestamptz;
    us      bigint;
    med     bigint;
BEGIN
    FOR i IN 1 .. p_warmup + p_iters LOOP
        cnt := 0;
        t0 := pg_catalog.clock_timestamp();
        FOR r IN EXECUTE p_sql LOOP
            cnt := cnt + 1;
        END LOOP;
        us := (extract(epoch FROM pg_catalog.clock_timestamp() - t0) * 1000000::numeric)::bigint;
        IF i > p_warmup THEN
            INSERT INTO bbf_bench.results VALUES (p_n, p_scenario, p_impl, i - p_warmup, us, cnt);
        END IF;
    END LOOP;
    SELECT percentile_disc(0.5) WITHIN GROUP (ORDER BY elapsed_us) INTO med
      FROM bbf_bench.results
     WHERE n_routines = p_n AND scenario = p_scenario AND impl = p_impl;
    RETURN med;
END
$$;

-- Rows of p_a not in p_b plus rows of p_b not in p_a (multiset difference,
-- whole rows compared as text). 0 means both queries return the same rows.
CREATE OR REPLACE FUNCTION bbfbench_dbo.bbf_except_all(p_a text, p_b text)
RETURNS bigint VOLATILE LANGUAGE plpgsql
AS $$
DECLARE
    cnt bigint;
BEGIN
    EXECUTE pg_catalog.format(
        'SELECT count(*) FROM ((SELECT a::text FROM (%1$s) AS a EXCEPT ALL SELECT b::text FROM (%2$s) AS b)'
        ' UNION ALL (SELECT b::text FROM (%2$s) AS b EXCEPT ALL SELECT a::text FROM (%1$s) AS a)) AS d',
        p_a, p_b) INTO cnt;
    RETURN cnt;
END
$$;

CREATE OR REPLACE FUNCTION bbfbench_dbo.bbf_explain(p_sql text)
RETURNS SETOF text VOLATILE LANGUAGE plpgsql
AS $$
BEGIN
    RETURN QUERY EXECUTE 'EXPLAIN (COSTS OFF) ' || p_sql;
END
$$;

CREATE OR REPLACE FUNCTION bbfbench_dbo.bbf_explain_analyze(p_sql text)
RETURNS SETOF text VOLATILE LANGUAGE plpgsql
AS $$
BEGIN
    RETURN QUERY EXECUTE 'EXPLAIN (ANALYZE, BUFFERS, COSTS OFF, TIMING OFF, SUMMARY OFF) ' || p_sql;
END
$$;

-- Reading pg_backend_memory_contexts and /proc/self/status needs privileges
-- that the T-SQL user dbo does not have, so these two helpers are SECURITY
-- DEFINER (created by jdbc_user, a superuser) and only dbo of bbfbench may run
-- them. They take no input that reaches a file name or a query.

-- Sum of total_bytes of the memory contexts of this backend: all of them when
-- p_top is NULL, else the subtree of the level-2 context named p_top (a child
-- of TopMemoryContext, for example TopPortalContext or CacheMemoryContext).
-- The context ids in path are numbered per call, so read the view once.
CREATE OR REPLACE FUNCTION bbfbench_dbo.bbf_ctx_bytes(p_top text DEFAULT NULL)
RETURNS bigint VOLATILE LANGUAGE sql SECURITY DEFINER SET search_path TO pg_catalog
AS $$
    WITH c AS MATERIALIZED (SELECT * FROM pg_catalog.pg_backend_memory_contexts),
         t AS (SELECT path[level] AS id FROM c WHERE level = 2 AND name = p_top LIMIT 1)
    SELECT sum(c.total_bytes)::bigint FROM c
     WHERE p_top IS NULL OR (SELECT id FROM t) = ANY (c.path)
$$;

-- One field of /proc/self/status of this backend, in kB.
CREATE OR REPLACE FUNCTION bbfbench_dbo.bbf_proc_status_kb(p_field text)
RETURNS bigint VOLATILE LANGUAGE sql SECURITY DEFINER SET search_path TO pg_catalog
AS $$
    SELECT (pg_catalog.regexp_match(pg_catalog.pg_read_file('/proc/self/status'),
                                    p_field || ':\s+(\d+) kB'))[1]::bigint
$$;

REVOKE ALL ON FUNCTION bbfbench_dbo.bbf_ctx_bytes(text) FROM PUBLIC;
REVOKE ALL ON FUNCTION bbfbench_dbo.bbf_proc_status_kb(text) FROM PUBLIC;
GRANT EXECUTE ON FUNCTION bbfbench_dbo.bbf_ctx_bytes(text) TO bbfbench_dbo;
GRANT EXECUTE ON FUNCTION bbfbench_dbo.bbf_proc_status_kb(text) TO bbfbench_dbo;

-- Memory of one full scan. Call it as the first statement of a new session.
-- It records the memory contexts and /proc/self/status of this backend, then
-- opens a cursor for p_sql, fetches every row (so every column is computed),
-- and records the sum of all memory context sizes while the cursor, and so the
-- scan's executor state, is still open. A non-NULL p_work_mem sets work_mem
-- for the rest of the transaction first (the materialized result of the C
-- function stays in memory up to work_mem and then spills to a temporary file).
DROP FUNCTION IF EXISTS bbfbench_dbo.bbf_measure_memory(int, text, text, text);
CREATE OR REPLACE FUNCTION bbfbench_dbo.bbf_measure_memory(p_n int, p_scenario text, p_impl text,
                                                          p_sql text, p_work_mem text DEFAULT NULL)
RETURNS bigint VOLATILE LANGUAGE plpgsql
AS $$
DECLARE
    base_ctx    bigint;
    base_portal bigint;
    base_cache  bigint;
    end_portal  bigint;
    end_cache   bigint;
    base_hwm    bigint;
    base_shmem  bigint;
    base_file   bigint;
    end_ctx     bigint;
    cnt         bigint := 0;
    c           refcursor;
    r           record;
BEGIN
    base_ctx := bbfbench_dbo.bbf_ctx_bytes();
    base_portal := bbfbench_dbo.bbf_ctx_bytes('TopPortalContext');
    base_cache := bbfbench_dbo.bbf_ctx_bytes('CacheMemoryContext');
    base_hwm := bbfbench_dbo.bbf_proc_status_kb('VmHWM');
    base_shmem := bbfbench_dbo.bbf_proc_status_kb('RssShmem');
    base_file := bbfbench_dbo.bbf_proc_status_kb('RssFile');
    IF p_work_mem IS NOT NULL THEN
        PERFORM pg_catalog.set_config('work_mem', p_work_mem, true);
    END IF;
    OPEN c FOR EXECUTE p_sql;
    LOOP
        FETCH c INTO r;
        EXIT WHEN NOT FOUND;
        cnt := cnt + 1;
    END LOOP;
    end_ctx := bbfbench_dbo.bbf_ctx_bytes();
    end_portal := bbfbench_dbo.bbf_ctx_bytes('TopPortalContext');
    end_cache := bbfbench_dbo.bbf_ctx_bytes('CacheMemoryContext');
    CLOSE c;
    INSERT INTO bbf_bench.memory VALUES
        (p_n, p_scenario, p_impl, cnt, end_ctx, base_ctx, end_portal, base_portal,
         end_cache, base_cache,
         bbfbench_dbo.bbf_proc_status_kb('VmHWM'),
         bbfbench_dbo.bbf_proc_status_kb('RssShmem'),
         bbfbench_dbo.bbf_proc_status_kb('RssFile'),
         base_hwm, base_shmem, base_file);
    RETURN cnt;
END
$$;

GRANT USAGE ON SCHEMA bbf_bench TO PUBLIC;
