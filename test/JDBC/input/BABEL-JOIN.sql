CREATE TABLE hb7966d_t1(
	id INT,
	comment NVARCHAR(20)
) 
go
CREATE TABLE hb7966d_t2(
	id INT,
	t1_id INT,
	PRIMARY KEY(id ASC)
) 
go
INSERT hb7966d_t1 VALUES (1, 'test')	
go
select * from hb7966d_t1 a left join hb7966d_t2 b on b.t1_id = a.id 
go

DROP Table hb7966d_t1
DROP Table hb7966d_t2
go