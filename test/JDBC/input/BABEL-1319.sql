CREATE TABLE [h6cc21c_Item] (
    [_id] int NOT NULL IDENTITY,
    [Name] nvarchar(max) NULL,
    CONSTRAINT [PK_Item] PRIMARY KEY ([_id])
)
GO

CREATE TABLE [h6cc21c_Tag] (  [_id] int NOT NULL IDENTITY,
    [Label] nvarchar(max) NULL,
    [Count] int NOT NULL,
    [Item_id] int NOT NULL,
    CONSTRAINT [PK_Tag] PRIMARY KEY ([_id]),
    CONSTRAINT [FK_Tag_Item_Item_id] FOREIGN KEY ([Item_id]) REFERENCES [h6cc21c_Item] ([_id]) ON DELETE CASCADE
)
GO

CREATE INDEX [IX_Tag_Item_id] ON [h6cc21c_Tag] ([Item_id])
GO

INSERT INTO [h6cc21c_Item] ([Name])
VALUES ('ItemOne')
GO

DELETE FROM [h6cc21c_Item] WHERE [Name] = 'ItemOne'
GO

DROP TABLE [h6cc21c_Tag]
GO
DROP TABLE [h6cc21c_Item]
GO