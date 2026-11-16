/* =====================================================================
   Visa Booking System - schema.sql  (SQL Server, T-SQL)
   Creates database VisaBooking if missing, then DROPS and RECREATES all
   tables. Safe to run repeatedly; it wipes existing data.
   Password hash format used by the API (Task 4):
     pbkdf2$sha256$<iterations>$<saltHex>$<hashHex>
   Graph note: CenterConnections stores each UNDIRECTED edge once
   (FromCenterId < ToCenterId). The API loads both directions in memory.
   ===================================================================== */
IF DB_ID(N'VisaBooking') IS NULL CREATE DATABASE VisaBooking;
GO
USE VisaBooking;
GO
SET NOCOUNT ON;

/* ---- drop (children first) ---- */
IF OBJECT_ID(N'dbo.AuditLog', N'U') IS NOT NULL DROP TABLE dbo.AuditLog;
IF OBJECT_ID(N'dbo.AgentAvailability', N'U') IS NOT NULL DROP TABLE dbo.AgentAvailability;
IF OBJECT_ID(N'dbo.ChatMessages', N'U') IS NOT NULL DROP TABLE dbo.ChatMessages;
IF OBJECT_ID(N'dbo.SupportTickets', N'U') IS NOT NULL DROP TABLE dbo.SupportTickets;
IF OBJECT_ID(N'dbo.ChatSessions', N'U') IS NOT NULL DROP TABLE dbo.ChatSessions;
IF OBJECT_ID(N'dbo.EmailOutbox', N'U') IS NOT NULL DROP TABLE dbo.EmailOutbox;
IF OBJECT_ID(N'dbo.Notifications', N'U') IS NOT NULL DROP TABLE dbo.Notifications;
IF OBJECT_ID(N'dbo.StatusHistory', N'U') IS NOT NULL DROP TABLE dbo.StatusHistory;
IF OBJECT_ID(N'dbo.Payments', N'U') IS NOT NULL DROP TABLE dbo.Payments;
IF OBJECT_ID(N'dbo.UploadedDocuments', N'U') IS NOT NULL DROP TABLE dbo.UploadedDocuments;
IF OBJECT_ID(N'dbo.Applicants', N'U') IS NOT NULL DROP TABLE dbo.Applicants;
IF OBJECT_ID(N'dbo.Bookings', N'U') IS NOT NULL DROP TABLE dbo.Bookings;
IF OBJECT_ID(N'dbo.Slots', N'U') IS NOT NULL DROP TABLE dbo.Slots;
IF OBJECT_ID(N'dbo.CenterVisaServices', N'U') IS NOT NULL DROP TABLE dbo.CenterVisaServices;
IF OBJECT_ID(N'dbo.CenterConnections', N'U') IS NOT NULL DROP TABLE dbo.CenterConnections;
IF OBJECT_ID(N'dbo.Centers', N'U') IS NOT NULL DROP TABLE dbo.Centers;
IF OBJECT_ID(N'dbo.RequiredDocuments', N'U') IS NOT NULL DROP TABLE dbo.RequiredDocuments;
IF OBJECT_ID(N'dbo.Visas', N'U') IS NOT NULL DROP TABLE dbo.Visas;
IF OBJECT_ID(N'dbo.VisaTypes', N'U') IS NOT NULL DROP TABLE dbo.VisaTypes;
IF OBJECT_ID(N'dbo.Countries', N'U') IS NOT NULL DROP TABLE dbo.Countries;
IF OBJECT_ID(N'dbo.Users', N'U') IS NOT NULL DROP TABLE dbo.Users;
IF OBJECT_ID(N'dbo.Cities', N'U') IS NOT NULL DROP TABLE dbo.Cities;

/* ---- reference data ---- */
CREATE TABLE dbo.Cities (
  CityId      INT IDENTITY(1,1) CONSTRAINT PK_Cities PRIMARY KEY,
  NameEn      NVARCHAR(80) NOT NULL,
  NameAr      NVARCHAR(80) NOT NULL,
  CountryCode CHAR(2) NOT NULL,
  Latitude    DECIMAL(9,6) NOT NULL,
  Longitude   DECIMAL(9,6) NOT NULL,
  CONSTRAINT UQ_Cities_NameEn UNIQUE (NameEn)
);

CREATE TABLE dbo.Users (
  UserId            INT IDENTITY(1,1) CONSTRAINT PK_Users PRIMARY KEY,
  FullName          NVARCHAR(120) NOT NULL,
  Email             NVARCHAR(150) NOT NULL,
  PasswordHash      NVARCHAR(255) NOT NULL,
  Role              VARCHAR(10) NOT NULL CONSTRAINT DF_Users_Role DEFAULT 'User',
  Phone             VARCHAR(30) NULL,
  Gender            CHAR(1) NULL,
  CityId            INT NULL,
  PreferredLanguage CHAR(2) NOT NULL CONSTRAINT DF_Users_Lang DEFAULT 'ar',
  IsActive          BIT NOT NULL CONSTRAINT DF_Users_Active DEFAULT 1,
  CreatedAt         DATETIME2 NOT NULL CONSTRAINT DF_Users_Created DEFAULT SYSUTCDATETIME(),
  CONSTRAINT UQ_Users_Email UNIQUE (Email),
  CONSTRAINT CK_Users_Role CHECK (Role IN ('User','Admin','Agent')),
  CONSTRAINT CK_Users_Gender CHECK (Gender IS NULL OR Gender IN ('M','F')),
  CONSTRAINT CK_Users_Lang CHECK (PreferredLanguage IN ('ar','en')),
  CONSTRAINT FK_Users_City FOREIGN KEY (CityId) REFERENCES dbo.Cities(CityId)
);

CREATE TABLE dbo.Countries (
  CountryId INT IDENTITY(1,1) CONSTRAINT PK_Countries PRIMARY KEY,
  Code      CHAR(2) NOT NULL,
  NameEn    NVARCHAR(80) NOT NULL,
  NameAr    NVARCHAR(80) NOT NULL,
  Region    NVARCHAR(40) NOT NULL,
  IsActive  BIT NOT NULL CONSTRAINT DF_Countries_Active DEFAULT 1,
  CONSTRAINT UQ_Countries_Code UNIQUE (Code)
);

CREATE TABLE dbo.VisaTypes (
  VisaTypeId    INT IDENTITY(1,1) CONSTRAINT PK_VisaTypes PRIMARY KEY,
  Code          VARCHAR(20) NOT NULL,
  NameEn        NVARCHAR(60) NOT NULL,
  NameAr        NVARCHAR(60) NOT NULL,
  DescriptionEn NVARCHAR(300) NULL,
  CONSTRAINT UQ_VisaTypes_Code UNIQUE (Code)
);

CREATE TABLE dbo.Visas (
  VisaId         INT IDENTITY(1,1) CONSTRAINT PK_Visas PRIMARY KEY,
  CountryId      INT NOT NULL,
  VisaTypeId     INT NOT NULL,
  Fee            DECIMAL(10,2) NOT NULL,
  Currency       CHAR(3) NOT NULL CONSTRAINT DF_Visas_Currency DEFAULT 'USD',
  ProcessingDays INT NOT NULL,
  ValidityDays   INT NOT NULL,
  MaxStayDays    INT NOT NULL,
  IsActive       BIT NOT NULL CONSTRAINT DF_Visas_Active DEFAULT 1,
  CONSTRAINT UQ_Visas_CountryType UNIQUE (CountryId, VisaTypeId),
  CONSTRAINT CK_Visas_Fee CHECK (Fee >= 0),
  CONSTRAINT CK_Visas_Days CHECK (ProcessingDays > 0 AND ValidityDays > 0 AND MaxStayDays > 0),
  CONSTRAINT FK_Visas_Country FOREIGN KEY (CountryId) REFERENCES dbo.Countries(CountryId),
  CONSTRAINT FK_Visas_Type FOREIGN KEY (VisaTypeId) REFERENCES dbo.VisaTypes(VisaTypeId)
);

CREATE TABLE dbo.RequiredDocuments (
  DocId       INT IDENTITY(1,1) CONSTRAINT PK_RequiredDocuments PRIMARY KEY,
  VisaId      INT NOT NULL,
  NameEn      NVARCHAR(150) NOT NULL,
  NameAr      NVARCHAR(150) NOT NULL,
  IsMandatory BIT NOT NULL CONSTRAINT DF_ReqDocs_Mandatory DEFAULT 1,
  CONSTRAINT FK_ReqDocs_Visa FOREIGN KEY (VisaId) REFERENCES dbo.Visas(VisaId) ON DELETE CASCADE
);

/* ---- application centers and the graph ---- */
CREATE TABLE dbo.Centers (
  CenterId  INT IDENTITY(1,1) CONSTRAINT PK_Centers PRIMARY KEY,
  Code      VARCHAR(10) NOT NULL,
  CityId    INT NOT NULL,
  NameEn    NVARCHAR(120) NOT NULL,
  NameAr    NVARCHAR(120) NOT NULL,
  Address   NVARCHAR(200) NULL,
  Latitude  DECIMAL(9,6) NOT NULL,
  Longitude DECIMAL(9,6) NOT NULL,
  Phone     VARCHAR(30) NULL,
  IsActive  BIT NOT NULL CONSTRAINT DF_Centers_Active DEFAULT 1,
  CONSTRAINT UQ_Centers_Code UNIQUE (Code),
  CONSTRAINT FK_Centers_City FOREIGN KEY (CityId) REFERENCES dbo.Cities(CityId)
);

CREATE TABLE dbo.CenterConnections (
  ConnectionId  INT IDENTITY(1,1) CONSTRAINT PK_CenterConnections PRIMARY KEY,
  FromCenterId  INT NOT NULL,
  ToCenterId    INT NOT NULL,
  TravelMinutes INT NOT NULL,
  CONSTRAINT UQ_CenterConnections UNIQUE (FromCenterId, ToCenterId),
  CONSTRAINT CK_CenterConn_Order CHECK (FromCenterId < ToCenterId),
  CONSTRAINT CK_CenterConn_Minutes CHECK (TravelMinutes > 0),
  CONSTRAINT FK_CenterConn_From FOREIGN KEY (FromCenterId) REFERENCES dbo.Centers(CenterId),
  CONSTRAINT FK_CenterConn_To FOREIGN KEY (ToCenterId) REFERENCES dbo.Centers(CenterId)
);

CREATE TABLE dbo.CenterVisaServices (
  CenterId   INT NOT NULL,
  VisaTypeId INT NOT NULL,
  CONSTRAINT PK_CenterVisaServices PRIMARY KEY (CenterId, VisaTypeId),
  CONSTRAINT FK_CVS_Center FOREIGN KEY (CenterId) REFERENCES dbo.Centers(CenterId),
  CONSTRAINT FK_CVS_Type FOREIGN KEY (VisaTypeId) REFERENCES dbo.VisaTypes(VisaTypeId)
);

CREATE TABLE dbo.Slots (
  SlotId      INT IDENTITY(1,1) CONSTRAINT PK_Slots PRIMARY KEY,
  CenterId    INT NOT NULL,
  VisaTypeId  INT NOT NULL,
  SlotDate    DATE NOT NULL,
  SlotTime    TIME(0) NOT NULL,
  Capacity    INT NOT NULL,
  BookedCount INT NOT NULL CONSTRAINT DF_Slots_Booked DEFAULT 0,
  CONSTRAINT UQ_Slots UNIQUE (CenterId, VisaTypeId, SlotDate, SlotTime),
  CONSTRAINT CK_Slots_Capacity CHECK (Capacity > 0),
  CONSTRAINT CK_Slots_Booked CHECK (BookedCount >= 0 AND BookedCount <= Capacity),
  CONSTRAINT FK_Slots_Center FOREIGN KEY (CenterId) REFERENCES dbo.Centers(CenterId),
  CONSTRAINT FK_Slots_Type FOREIGN KEY (VisaTypeId) REFERENCES dbo.VisaTypes(VisaTypeId)
);

/* ---- bookings ---- */
CREATE TABLE dbo.Bookings (
  BookingId     INT IDENTITY(1,1) CONSTRAINT PK_Bookings PRIMARY KEY,
  ReferenceCode VARCHAR(20) NOT NULL,
  UserId        INT NOT NULL,
  VisaId        INT NOT NULL,
  SlotId        INT NOT NULL,
  Status        VARCHAR(30) NOT NULL CONSTRAINT DF_Bookings_Status DEFAULT 'Submitted',
  FeeAmount     DECIMAL(10,2) NOT NULL,
  TravelDate    DATE NULL,
  Notes         NVARCHAR(500) NULL,
  CreatedAt     DATETIME2 NOT NULL CONSTRAINT DF_Bookings_Created DEFAULT SYSUTCDATETIME(),
  UpdatedAt     DATETIME2 NOT NULL CONSTRAINT DF_Bookings_Updated DEFAULT SYSUTCDATETIME(),
  CONSTRAINT UQ_Bookings_Ref UNIQUE (ReferenceCode),
  CONSTRAINT CK_Bookings_Status CHECK (Status IN ('Submitted','PaymentPending','Paid','DocumentsUnderReview',
      'AdditionalDocumentsRequired','AppointmentConfirmed','Approved','Rejected','Cancelled')),
  CONSTRAINT CK_Bookings_Fee CHECK (FeeAmount >= 0),
  CONSTRAINT FK_Bookings_User FOREIGN KEY (UserId) REFERENCES dbo.Users(UserId),
  CONSTRAINT FK_Bookings_Visa FOREIGN KEY (VisaId) REFERENCES dbo.Visas(VisaId),
  CONSTRAINT FK_Bookings_Slot FOREIGN KEY (SlotId) REFERENCES dbo.Slots(SlotId)
);

CREATE TABLE dbo.Applicants (
  ApplicantId    INT IDENTITY(1,1) CONSTRAINT PK_Applicants PRIMARY KEY,
  BookingId      INT NOT NULL,
  FullName       NVARCHAR(120) NOT NULL,
  PassportNumber VARCHAR(20) NOT NULL,
  Nationality    NVARCHAR(60) NOT NULL,
  DateOfBirth    DATE NOT NULL,
  Gender         CHAR(1) NULL,
  PassportExpiry DATE NOT NULL,
  Phone          VARCHAR(30) NULL,
  Email          NVARCHAR(150) NULL,
  CONSTRAINT CK_Applicants_Gender CHECK (Gender IS NULL OR Gender IN ('M','F')),
  CONSTRAINT FK_Applicants_Booking FOREIGN KEY (BookingId) REFERENCES dbo.Bookings(BookingId)
);

CREATE TABLE dbo.UploadedDocuments (
  DocumentId    INT IDENTITY(1,1) CONSTRAINT PK_UploadedDocuments PRIMARY KEY,
  BookingId     INT NOT NULL,
  RequiredDocId INT NULL,
  FileName      NVARCHAR(200) NOT NULL,
  StoredPath    NVARCHAR(400) NOT NULL,
  ContentType   VARCHAR(100) NOT NULL,
  SizeBytes     BIGINT NOT NULL,
  Status        VARCHAR(20) NOT NULL CONSTRAINT DF_UpDocs_Status DEFAULT 'Pending',
  UploadedAt    DATETIME2 NOT NULL CONSTRAINT DF_UpDocs_Uploaded DEFAULT SYSUTCDATETIME(),
  CONSTRAINT CK_UpDocs_Status CHECK (Status IN ('Pending','Accepted','Rejected')),
  CONSTRAINT FK_UpDocs_Booking FOREIGN KEY (BookingId) REFERENCES dbo.Bookings(BookingId),
  CONSTRAINT FK_UpDocs_ReqDoc FOREIGN KEY (RequiredDocId) REFERENCES dbo.RequiredDocuments(DocId)
);

CREATE TABLE dbo.Payments (
  PaymentId   INT IDENTITY(1,1) CONSTRAINT PK_Payments PRIMARY KEY,
  BookingId   INT NOT NULL,
  Amount      DECIMAL(10,2) NOT NULL,
  Currency    CHAR(3) NOT NULL CONSTRAINT DF_Payments_Currency DEFAULT 'USD',
  Method      VARCHAR(30) NOT NULL CONSTRAINT DF_Payments_Method DEFAULT 'SimulatedCard',
  CardLast4   CHAR(4) NULL,            -- masked reference only; never store card numbers
  Status      VARCHAR(20) NOT NULL,
  ProviderRef VARCHAR(50) NULL,
  FailureReason VARCHAR(40) NULL,      -- CARD_DECLINED, INSUFFICIENT_FUNDS, CARD_EXPIRED, INCORRECT_CVC
  CreatedAt   DATETIME2 NOT NULL CONSTRAINT DF_Payments_Created DEFAULT SYSUTCDATETIME(),
  CONSTRAINT CK_Payments_Status CHECK (Status IN ('Success','Failed','Refunded')),
  CONSTRAINT CK_Payments_Amount CHECK (Amount >= 0),
  CONSTRAINT FK_Payments_Booking FOREIGN KEY (BookingId) REFERENCES dbo.Bookings(BookingId)
);

CREATE TABLE dbo.StatusHistory (
  HistoryId INT IDENTITY(1,1) CONSTRAINT PK_StatusHistory PRIMARY KEY,
  BookingId INT NOT NULL,
  OldStatus VARCHAR(30) NULL,
  NewStatus VARCHAR(30) NOT NULL,
  Note      NVARCHAR(500) NULL,
  ChangedBy INT NULL,
  ChangedAt DATETIME2 NOT NULL CONSTRAINT DF_StatusHistory_Changed DEFAULT SYSUTCDATETIME(),
  CONSTRAINT FK_StatusHistory_Booking FOREIGN KEY (BookingId) REFERENCES dbo.Bookings(BookingId),
  CONSTRAINT FK_StatusHistory_User FOREIGN KEY (ChangedBy) REFERENCES dbo.Users(UserId)
);

CREATE TABLE dbo.Notifications (
  NotificationId   INT IDENTITY(1,1) CONSTRAINT PK_Notifications PRIMARY KEY,
  UserId           INT NOT NULL,
  NotificationType VARCHAR(30) NOT NULL,
  Title            NVARCHAR(150) NOT NULL,   -- event key, e.g. payment.success or status.Paid (the front-end translates it)
  Body             NVARCHAR(500) NOT NULL,   -- the event's parameters as JSON, e.g. {"reference":"VB-..."}
  IsRead           BIT NOT NULL CONSTRAINT DF_Notif_Read DEFAULT 0,
  BookingId        INT NULL,
  CreatedAt        DATETIME2 NOT NULL CONSTRAINT DF_Notif_Created DEFAULT SYSUTCDATETIME(),
  CONSTRAINT FK_Notif_User FOREIGN KEY (UserId) REFERENCES dbo.Users(UserId),
  CONSTRAINT FK_Notif_Booking FOREIGN KEY (BookingId) REFERENCES dbo.Bookings(BookingId)
);

CREATE TABLE dbo.EmailOutbox (
  EmailId   INT IDENTITY(1,1) CONSTRAINT PK_EmailOutbox PRIMARY KEY,
  ToEmail   NVARCHAR(150) NOT NULL,
  Subject   NVARCHAR(200) NOT NULL,
  Body      NVARCHAR(MAX) NOT NULL,
  Status    VARCHAR(15) NOT NULL CONSTRAINT DF_Email_Status DEFAULT 'Pending',
  CreatedAt DATETIME2 NOT NULL CONSTRAINT DF_Email_Created DEFAULT SYSUTCDATETIME(),
  SentAt    DATETIME2 NULL,
  CONSTRAINT CK_Email_Status CHECK (Status IN ('Pending','Sent','Failed'))
);

/* ---- chat and human support ---- */
CREATE TABLE dbo.ChatSessions (
  SessionId   INT IDENTITY(1,1) CONSTRAINT PK_ChatSessions PRIMARY KEY,
  UserId      INT NULL,
  Language    CHAR(2) NOT NULL CONSTRAINT DF_Chat_Lang DEFAULT 'ar',
  Status      VARCHAR(20) NOT NULL CONSTRAINT DF_Chat_Status DEFAULT 'AI',
  CreatedAt   DATETIME2 NOT NULL CONSTRAINT DF_Chat_Created DEFAULT SYSUTCDATETIME(),
  EscalatedAt DATETIME2 NULL,
  ClosedAt    DATETIME2 NULL,
  CONSTRAINT CK_Chat_Status CHECK (Status IN ('AI','Escalated','HumanActive','Closed')),
  CONSTRAINT FK_Chat_User FOREIGN KEY (UserId) REFERENCES dbo.Users(UserId)
);

CREATE TABLE dbo.ChatMessages (
  MessageId   BIGINT IDENTITY(1,1) CONSTRAINT PK_ChatMessages PRIMARY KEY,
  SessionId   INT NOT NULL,
  Sender      VARCHAR(10) NOT NULL,
  MessageText NVARCHAR(MAX) NOT NULL,
  Provider    VARCHAR(30) NULL,            -- which AI provider answered (groq, ollama, faq...)
  Confidence  DECIMAL(4,3) NULL,
  NeedsHuman  BIT NOT NULL CONSTRAINT DF_ChatMsg_Needs DEFAULT 0,
  Feedback    SMALLINT NULL,               -- 1 = thumbs up, -1 = thumbs down
  CreatedAt   DATETIME2 NOT NULL CONSTRAINT DF_ChatMsg_Created DEFAULT SYSUTCDATETIME(),
  CONSTRAINT CK_ChatMsg_Sender CHECK (Sender IN ('user','bot','agent','system')),
  CONSTRAINT CK_ChatMsg_Feedback CHECK (Feedback IS NULL OR Feedback IN (-1, 1)),
  CONSTRAINT FK_ChatMsg_Session FOREIGN KEY (SessionId) REFERENCES dbo.ChatSessions(SessionId)
);

CREATE TABLE dbo.SupportTickets (
  TicketId          INT IDENTITY(1,1) CONSTRAINT PK_SupportTickets PRIMARY KEY,
  SessionId         INT NULL,
  UserId            INT NOT NULL,
  BookingId         INT NULL,
  Subject           NVARCHAR(200) NOT NULL,
  Status            VARCHAR(20) NOT NULL CONSTRAINT DF_Tickets_Status DEFAULT 'Open',
  Priority          TINYINT NOT NULL CONSTRAINT DF_Tickets_Priority DEFAULT 2,
  AssignedAgentId   INT NULL,
  EscalationReason  NVARCHAR(100) NULL,
  InternalNotes     NVARCHAR(MAX) NULL,
  Rating            TINYINT NULL,
  RatingComment     NVARCHAR(500) NULL,
  CreatedAt         DATETIME2 NOT NULL CONSTRAINT DF_Tickets_Created DEFAULT SYSUTCDATETIME(),
  UpdatedAt         DATETIME2 NOT NULL CONSTRAINT DF_Tickets_Updated DEFAULT SYSUTCDATETIME(),
  ResolvedAt        DATETIME2 NULL,
  CONSTRAINT CK_Tickets_Status CHECK (Status IN ('Open','Assigned','WaitingForUser','Resolved','Closed')),
  CONSTRAINT CK_Tickets_Priority CHECK (Priority BETWEEN 1 AND 3),
  CONSTRAINT CK_Tickets_Rating CHECK (Rating IS NULL OR Rating BETWEEN 1 AND 5),
  CONSTRAINT FK_Tickets_Session FOREIGN KEY (SessionId) REFERENCES dbo.ChatSessions(SessionId),
  CONSTRAINT FK_Tickets_User FOREIGN KEY (UserId) REFERENCES dbo.Users(UserId),
  CONSTRAINT FK_Tickets_Booking FOREIGN KEY (BookingId) REFERENCES dbo.Bookings(BookingId),
  CONSTRAINT FK_Tickets_Agent FOREIGN KEY (AssignedAgentId) REFERENCES dbo.Users(UserId)
);

CREATE TABLE dbo.AgentAvailability (
  AgentId    INT NOT NULL CONSTRAINT PK_AgentAvailability PRIMARY KEY,
  IsOnline   BIT NOT NULL CONSTRAINT DF_Agent_Online DEFAULT 0,
  LastSeenAt DATETIME2 NULL,
  CONSTRAINT FK_Agent_User FOREIGN KEY (AgentId) REFERENCES dbo.Users(UserId)
);

CREATE TABLE dbo.AuditLog (
  AuditId    BIGINT IDENTITY(1,1) CONSTRAINT PK_AuditLog PRIMARY KEY,
  UserId     INT NULL,
  ActionType VARCHAR(50) NOT NULL,
  EntityType VARCHAR(50) NOT NULL,
  EntityId   VARCHAR(50) NULL,
  Details    NVARCHAR(MAX) NULL,
  IpAddress  VARCHAR(45) NULL,
  CreatedAt  DATETIME2 NOT NULL CONSTRAINT DF_Audit_Created DEFAULT SYSUTCDATETIME(),
  CONSTRAINT FK_Audit_User FOREIGN KEY (UserId) REFERENCES dbo.Users(UserId)
);

/* ---- indexes for the queries the API will run most ---- */
CREATE INDEX IX_Slots_Search ON dbo.Slots (VisaTypeId, SlotDate) INCLUDE (CenterId, Capacity, BookedCount);
CREATE INDEX IX_Slots_Center ON dbo.Slots (CenterId, SlotDate);
CREATE INDEX IX_Bookings_User ON dbo.Bookings (UserId, CreatedAt DESC);
CREATE INDEX IX_Bookings_Status ON dbo.Bookings (Status);
CREATE INDEX IX_Bookings_Slot ON dbo.Bookings (SlotId);
CREATE INDEX IX_Visas_Country ON dbo.Visas (CountryId);
CREATE INDEX IX_ReqDocs_Visa ON dbo.RequiredDocuments (VisaId);
CREATE INDEX IX_StatusHistory_Booking ON dbo.StatusHistory (BookingId, ChangedAt);
CREATE INDEX IX_Notif_User ON dbo.Notifications (UserId, IsRead, CreatedAt DESC);
CREATE INDEX IX_Payments_Booking ON dbo.Payments (BookingId);
CREATE INDEX IX_Applicants_Booking ON dbo.Applicants (BookingId);
CREATE INDEX IX_UpDocs_Booking ON dbo.UploadedDocuments (BookingId);
CREATE INDEX IX_ChatMsg_Session ON dbo.ChatMessages (SessionId, CreatedAt);
CREATE INDEX IX_Tickets_Queue ON dbo.SupportTickets (Status, Priority, CreatedAt);
CREATE INDEX IX_Tickets_Agent ON dbo.SupportTickets (AssignedAgentId, Status);
CREATE INDEX IX_Audit_Created ON dbo.AuditLog (CreatedAt DESC);
GO
