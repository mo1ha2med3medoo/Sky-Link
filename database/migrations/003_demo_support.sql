USE VisaBooking;
GO
IF NOT EXISTS (SELECT 1 FROM dbo.ChatSessions)
BEGIN
  DECLARE @u2 INT = (SELECT UserId FROM dbo.Users WHERE Email = 'user2@visa-demo.example');
  DECLARE @u3 INT = (SELECT UserId FROM dbo.Users WHERE Email = 'user3@visa-demo.example');
  DECLARE @a1 INT = (SELECT UserId FROM dbo.Users WHERE Email = 'agent1@visa-demo.example');
  DECLARE @agentName NVARCHAR(120) = (SELECT FullName FROM dbo.Users WHERE UserId = @a1);
  DECLARE @s INT;
  
  -- 1) a conversation that is waiting for an agent (so the agents' inbox is not empty at the start of a demo)
  INSERT dbo.ChatSessions (UserId, Language, Status, CreatedAt, EscalatedAt)
  VALUES (@u3, 'ar', 'Escalated', DATEADD(MINUTE, -9, SYSUTCDATETIME()), DATEADD(MINUTE, -8, SYSUTCDATETIME()));
  SET @s = SCOPE_IDENTITY();
  INSERT dbo.SupportTickets (SessionId, UserId, Subject, Status, EscalationReason)
  VALUES (@s, @u3, N'الدفع بالبطاقة بيفشل', 'Open', N'The applicant asked for a person');
  INSERT dbo.ChatMessages (SessionId, Sender, MessageText, CreatedAt) VALUES
    (@s, 'user', N'الدفع بالبطاقة بيفشل', DATEADD(MINUTE, -9, SYSUTCDATETIME())),
    (@s, 'bot',  N'جرّب بطاقة تانية أو راجع بيانات البطاقة والتاريخ.', DATEADD(MINUTE, -9, SYSUTCDATETIME())),
    (@s, 'user', N'جربت أكتر من بطاقة. عايز اكلم موظف', DATEADD(MINUTE, -8, SYSUTCDATETIME()));
  
  -- 2) a finished conversation with a 5-star rating
  INSERT dbo.ChatSessions (UserId, Language, Status, CreatedAt, EscalatedAt, ClosedAt)
  VALUES (@u2, 'ar', 'Closed', DATEADD(HOUR, -3, SYSUTCDATETIME()), DATEADD(HOUR, -3, SYSUTCDATETIME()), DATEADD(MINUTE, -170, SYSUTCDATETIME()));
  SET @s = SCOPE_IDENTITY();
  INSERT dbo.SupportTickets (SessionId, UserId, Subject, Status, AssignedAgentId, EscalationReason, Rating, RatingComment, ResolvedAt)
  VALUES (@s, @u2, N'عايز اغير موعد الحجز', 'Resolved', @a1, N'The applicant asked for a person', 5, N'خدمة ممتازة وسريعة', DATEADD(MINUTE, -170, SYSUTCDATETIME()));
  INSERT dbo.ChatMessages (SessionId, Sender, MessageText, CreatedAt) VALUES
    (@s, 'user',   N'عايز اغير موعد الحجز', DATEADD(MINUTE, -180, SYSUTCDATETIME())),
    (@s, 'system', N'joined|' + @agentName, DATEADD(MINUTE, -178, SYSUTCDATETIME())),
    (@s, 'agent',  N'أهلاً بيك! افتح حجوزاتي واختار الحجز ثم اضغط تغيير الموعد.', DATEADD(MINUTE, -176, SYSUTCDATETIME())),
    (@s, 'user',   N'تمام شكراً جداً', DATEADD(MINUTE, -172, SYSUTCDATETIME())),
    (@s, 'system', N'closed|user', DATEADD(MINUTE, -170, SYSUTCDATETIME()));
  
END
GO
