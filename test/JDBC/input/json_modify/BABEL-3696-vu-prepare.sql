create view h45fc37_babel_3696_1 as
SELECT json_modify('{"Brand":"HP","Product":"Laptop","Accessories":["Keyboard","Mouse","Monitor"]}', '$.Accessories', JSON_QUERY('["Mouse","Monitor"]'))
go

create view h45fc37_babel_3696_2 as
SELECT json_modify('{"Brand":"HP","Product":"Laptop"}', '$.Accessories', JSON_Query('["Keyboard","Mouse","Monitor"]'))
go

create view h45fc37_babel_3696_3 as
select JSON_MODIFY(JSON_MODIFY('{"Brand":"HP","Product":"Laptop"}', '$.Parts', JSON_VALUE('{"Brand":"HP","Product":"Laptop"}','$.Product')), '$.Product',NULL)
go

create view h45fc37_babel_3696_4 as
select JSON_MODIFY(JSON_MODIFY('{"Brand":"HP","Product":"Laptop","Accessories":["Keyboard","Mouse","Monitor"]}', '$.Accessories', JSON_QUERY('["HDMI","USB"]')), '$.Brand', 'Lenovo')
go


create view h45fc37_babel_3696_5 as
select JSON_MODIFY('{"name":"John","skills":["C#","SQL"]}','$.skills',JSON_QUERY('["C#","T-SQL","Azure"]')) 
go


create table h45fc37_t1 (x nvarchar(20))
insert into h45fc37_t1 values ('some string')
go

create view h45fc37_babel_3696_6 as
select json_modify('{"a":"b"}', '$.a', x) from (select * from h45fc37_t1 for json path) a ([x])
go

create view h45fc37_babel_3696_7 as
select json_modify('{"a":"b"}', '$.a', x) from (select * from h45fc37_t1 for json path, without_array_wrapper) a ([x])
go

create view h45fc37_babel_3696_8 as
select json_modify('{"a":"b"}', '$.a', json_modify('{"a":"b"}', '$.a', 'c'))
go


create view h45fc37_babel_3696_9 as
select json_modify('{"a":"b"}', '$.a', json_modify('{"a":"b"}', 'STRICT $.a', 'c'))
go

create procedure h45fc37_babel_3696_10
as
begin
DECLARE @data NVARCHAR(4000)
SET @data=N'{  
    "Suspect": {    
       "Name": "Homer Simpson",  
       "Address": {    
         "City": "Dunedin",  
         "Region": "Otago",  
         "Country": "New Zealand"  
       },  
       "Hobbies": ["Eating", "Sleeping", "Base Jumping"]  
    }
 }'
select JSON_MODIFY(@data,'$.Suspect.Address.City', 'Timaru') AS 'Modified Array';
end;
go

create procedure h45fc37_babel_3696_11
as
begin
DECLARE @data NVARCHAR(4000)
SET @data=N'{  
    "Suspect": {    
       "Name": "Homer Simpson",  
       "Address": {    
         "City": "Dunedin",  
         "Region": "Otago",  
         "Country": "New Zealand"  
       },  
       "Hobbies": ["Eating", "Sleeping", "Base Jumping"]  
    }
 }'
select JSON_MODIFY(@data,'$.Suspect.Hobbies', JSON_QUERY('["Chess", "Brain Surgery"]')) AS 'Updated Hobbies';
end;
go
