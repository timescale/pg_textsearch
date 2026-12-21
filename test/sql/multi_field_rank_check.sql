-- Compare a weighted public ranking with the exhaustive field oracle.
-- Callers set :label, :weight (a literal the planner sees) and :oracle.
SELECT :'label' || ' ' || (
    WITH public_rank AS (
        SELECT id, ROUND(score::numeric, 12) AS score,
               row_number() OVER (ORDER BY score, ctid) AS rank
        FROM (
            SELECT id, ctid, multi_field_rank_docs <@> bm25_query('multi_field_rank_idx',
                bm25_field('title', 'running', :weight), bm25_field('body', 'ERR-1042', 1.0)) AS score
            FROM multi_field_rank_docs
            ORDER BY multi_field_rank_docs <@> bm25_query('multi_field_rank_idx',
                bm25_field('title', 'running', :weight), bm25_field('body', 'ERR-1042', 1.0))
            LIMIT 20
        ) ranked
    )
    SELECT (SELECT count(*) FROM public_rank) > 0 AND NOT EXISTS (
        (SELECT * FROM public_rank
         EXCEPT ALL SELECT * FROM oracle_field_rank(:'oracle'))
        UNION ALL
        (SELECT * FROM oracle_field_rank(:'oracle')
         EXCEPT ALL SELECT * FROM public_rank)
    )
)::text;
