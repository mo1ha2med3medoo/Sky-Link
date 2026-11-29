USE VisaBooking;
GO
SET NOCOUNT ON;
DECLARE @today DATE = CAST(SYSDATETIME() AS DATE);

/* ---------- 0. clear existing data (children first) ---------- */
DELETE FROM dbo.AuditLog;
DELETE FROM dbo.AgentAvailability;
DELETE FROM dbo.ChatMessages;
DELETE FROM dbo.SupportTickets;
DELETE FROM dbo.ChatSessions;
DELETE FROM dbo.EmailOutbox;
DELETE FROM dbo.Notifications;
DELETE FROM dbo.StatusHistory;
DELETE FROM dbo.Payments;
DELETE FROM dbo.UploadedDocuments;
DELETE FROM dbo.Applicants;
DELETE FROM dbo.Bookings;
DELETE FROM dbo.Slots;
DELETE FROM dbo.CenterVisaServices;
DELETE FROM dbo.CenterConnections;
DELETE FROM dbo.Centers;
DELETE FROM dbo.RequiredDocuments;
DELETE FROM dbo.Visas;
DELETE FROM dbo.VisaTypes;
DELETE FROM dbo.Countries;
DELETE FROM dbo.Users;
DELETE FROM dbo.Cities;

/* ---------- 1. cities (9 Egyptian + 3 international) ---------- */
INSERT dbo.Cities (NameEn, NameAr, CountryCode, Latitude, Longitude) VALUES
(N'Cairo',      N'القاهرة',    'EG', 30.044400, 31.235700),
(N'Giza',       N'الجيزة',     'EG', 30.013100, 31.208900),
(N'Alexandria', N'الإسكندرية', 'EG', 31.200100, 29.918700),
(N'Mansoura',   N'المنصورة',   'EG', 31.040900, 31.378500),
(N'Arish',      N'العريش',     'EG', 31.131600, 33.798400),
(N'Luxor',      N'الأقصر',     'EG', 25.687200, 32.639600),
(N'Aswan',      N'أسوان',      'EG', 24.088900, 32.899800),
(N'Hurghada',   N'الغردقة',    'EG', 27.257900, 33.811600),
(N'Assiut',     N'أسيوط',      'EG', 27.180900, 31.183700),
(N'Dubai',      N'دبي',        'AE', 25.204800, 55.270800),
(N'Riyadh',     N'الرياض',     'SA', 24.713600, 46.675300),
(N'Istanbul',   N'إسطنبول',    'TR', 41.008200, 28.978400);

/* ---------- 2. users: 1 admin, 2 agents, 3 users ---------- */
INSERT dbo.Users (FullName, Email, PasswordHash, Role, Phone, Gender, CityId, PreferredLanguage) VALUES
(N'Admin Demo',   'admin@visa-demo.example',  'pbkdf2$sha256$120000$aac93143bef3b1d28962d22f9ca74d4f$56d7fa1a0516a348ba858454718e65f3eab605c88229cf1b5a53c75140dffb0a',  'Admin', '+20 100 000 0001', NULL, (SELECT CityId FROM dbo.Cities WHERE NameEn = N'Cairo'), 'en'),
(N'Mona Adel',    'agent1@visa-demo.example', 'pbkdf2$sha256$120000$d586449bb83f2c036490d07095f174e3$7a109321d4f278dfe21a16de814d153a53fb87c32be6136b436182427a13da68', 'Agent', '+20 100 000 0002', 'F',  (SELECT CityId FROM dbo.Cities WHERE NameEn = N'Cairo'), 'ar'),
(N'Karim Samir',  'agent2@visa-demo.example', 'pbkdf2$sha256$120000$80c79d4d3a2114b6b6308e1d772f849c$775e86ca6504e2df7226c7bad182c9c0b02e2ab4797aaebe609e0fff3a36d1bd', 'Agent', '+20 100 000 0003', 'M',  (SELECT CityId FROM dbo.Cities WHERE NameEn = N'Alexandria'), 'ar'),
(N'Ahmed Hassan', 'user1@visa-demo.example',  'pbkdf2$sha256$120000$a9a7052027a8dc4000530ff60f2e453c$2d37f91a941ca1c97d5af21a39d725fd426c3ee7de9f5f245c4da0a5b8580551',  'User',  '+20 100 000 0011', 'M',  (SELECT CityId FROM dbo.Cities WHERE NameEn = N'Cairo'), 'ar'),
(N'Sara Mahmoud', 'user2@visa-demo.example',  'pbkdf2$sha256$120000$e3645af7d48de8783938f15e8511e52b$94ad5a5856e70a798cd234c96603fd0b283a0540fcf450859768afb1c20ff135',  'User',  '+20 100 000 0012', 'F',  (SELECT CityId FROM dbo.Cities WHERE NameEn = N'Alexandria'), 'ar'),
(N'Omar Khaled',  'user3@visa-demo.example',  'pbkdf2$sha256$120000$6ff321efa201c9eae121a6d8eed42aa6$34fff71e98ad057fcf00b6ee57e97cd5a9a666c715de56b8e7102ae55f1cb41d',  'User',  '+20 100 000 0013', 'M',  (SELECT CityId FROM dbo.Cities WHERE NameEn = N'Luxor'), 'en');

/* ---------- 3. destination countries (20) and visa types (9) ---------- */
INSERT dbo.Countries (Code, NameEn, NameAr, Region) VALUES
('SA', N'Saudi Arabia',   N'المملكة العربية السعودية', N'Middle East'),
('AE', N'United Arab Emirates', N'الإمارات العربية المتحدة', N'Middle East'),
('TR', N'Turkey',         N'تركيا',   N'Middle East'),
('JO', N'Jordan',         N'الأردن',  N'Middle East'),
('QA', N'Qatar',          N'قطر',     N'Middle East'),
('KW', N'Kuwait',         N'الكويت',  N'Middle East'),
('GB', N'United Kingdom', N'المملكة المتحدة', N'Europe'),
('FR', N'France',         N'فرنسا',   N'Europe'),
('DE', N'Germany',        N'ألمانيا', N'Europe'),
('IT', N'Italy',          N'إيطاليا', N'Europe'),
('ES', N'Spain',          N'إسبانيا', N'Europe'),
('GR', N'Greece',         N'اليونان', N'Europe'),
('US', N'United States',  N'الولايات المتحدة', N'North America'),
('CA', N'Canada',         N'كندا',    N'North America'),
('AU', N'Australia',      N'أستراليا', N'Oceania'),
('JP', N'Japan',          N'اليابان', N'Asia'),
('KR', N'South Korea',    N'كوريا الجنوبية', N'Asia'),
('MY', N'Malaysia',       N'ماليزيا', N'Asia'),
('TH', N'Thailand',       N'تايلاند', N'Asia'),
('CN', N'China',          N'الصين',   N'Asia');

INSERT dbo.VisaTypes (Code, NameEn, NameAr, DescriptionEn) VALUES
('TOURIST',  N'Tourist',       N'سياحة',        N'Short leisure visit and sightseeing.'),
('BUSINESS', N'Business',      N'أعمال',        N'Meetings, conferences and business trips.'),
('STUDENT',  N'Student',       N'دراسة',        N'Study at an accredited school or university.'),
('WORK',     N'Work',          N'عمل',          N'Employment with a sponsoring employer.'),
('TRANSIT',  N'Transit',       N'عبور',         N'Short stopover on the way to another country.'),
('FAMILY',   N'Family Visit',  N'زيارة عائلية', N'Visiting relatives who live in the destination country.'),
('MEDICAL',  N'Medical',       N'علاج',         N'Medical treatment at an approved hospital.'),
('UMRAH',    N'Umrah',         N'عمرة',         N'Umrah pilgrimage to Makkah and Madinah.'),
('HAJJ',     N'Hajj',          N'حج',           N'Hajj pilgrimage (seasonal, quota based).');

/* ---------- 4. visas: fee / processing time per country and type ---------- */
DROP TABLE IF EXISTS #CF;
CREATE TABLE #CF (Code CHAR(2) PRIMARY KEY, Factor DECIMAL(4,2) NOT NULL, ProcMult DECIMAL(4,2) NOT NULL);
INSERT #CF VALUES
('SA',1.00,1.0),('AE',1.20,1.0),('TR',0.70,1.0),('JO',0.60,1.0),('QA',1.10,1.0),('KW',0.90,1.0),
('GB',2.20,2.0),('FR',1.50,2.0),('DE',1.50,2.0),('IT',1.40,2.0),('ES',1.40,2.0),('GR',1.30,2.0),
('US',2.50,3.0),('CA',1.90,3.0),('AU',2.00,2.5),('JP',1.20,1.5),('KR',1.10,1.0),('MY',0.80,1.0),
('TH',0.70,1.0),('CN',1.10,1.5);

DROP TABLE IF EXISTS #TB;
CREATE TABLE #TB (Code VARCHAR(20) PRIMARY KEY, BaseFee DECIMAL(8,2) NOT NULL, BaseDays INT NOT NULL, Validity INT NOT NULL, MaxStay INT NOT NULL);
INSERT #TB VALUES
('TOURIST',60,7,90,30),('BUSINESS',90,10,180,30),('TRANSIT',30,3,15,5),('FAMILY',70,14,90,30),
('STUDENT',110,21,365,365),('WORK',160,30,365,365),('MEDICAL',80,10,60,30),('UMRAH',120,5,90,30),('HAJJ',450,60,45,40);

INSERT dbo.Visas (CountryId, VisaTypeId, Fee, ProcessingDays, ValidityDays, MaxStayDays)
SELECT c.CountryId, t.VisaTypeId,
       ROUND(tb.BaseFee * cf.Factor, 0),
       CAST(CEILING(tb.BaseDays * cf.ProcMult) AS INT),
       tb.Validity, tb.MaxStay
FROM dbo.Countries c
JOIN #CF cf ON cf.Code = c.Code
CROSS JOIN dbo.VisaTypes t
JOIN #TB tb ON tb.Code = t.Code
WHERE t.Code IN ('TOURIST','BUSINESS','TRANSIT','FAMILY')
   OR (t.Code = 'STUDENT' AND c.Code NOT IN ('SA','KW','QA'))
   OR (t.Code = 'WORK'    AND c.Code IN ('AE','SA','QA','KW','GB','DE','CA','AU','US','JP','MY'))
   OR (t.Code = 'MEDICAL' AND c.Code IN ('TR','JO','AE','DE','GB','KR','TH','MY','ES','IT'))
   OR (t.Code IN ('UMRAH','HAJJ') AND c.Code = 'SA');

/* ---------- 5. required documents per visa ---------- */
DROP TABLE IF EXISTS #Docs;
CREATE TABLE #Docs (TypeCode VARCHAR(20) NOT NULL, NameEn NVARCHAR(150) NOT NULL, NameAr NVARCHAR(150) NOT NULL, IsMandatory BIT NOT NULL);
INSERT #Docs VALUES
('ALL',      N'Passport valid for at least 6 months', N'جواز سفر ساري لمدة 6 أشهر على الأقل', 1),
('ALL',      N'Recent passport-size photo',           N'صورة شخصية حديثة', 1),
('ALL',      N'Completed application form',           N'استمارة الطلب مكتملة', 1),
('TOURIST',  N'Hotel booking confirmation',           N'تأكيد حجز الفندق', 1),
('TOURIST',  N'Round-trip flight reservation',        N'حجز طيران ذهاب وعودة', 1),
('TOURIST',  N'Bank statement (last 3 months)',       N'كشف حساب بنكي لآخر 3 أشهر', 1),
('BUSINESS', N'Invitation letter from host company',  N'خطاب دعوة من الشركة المضيفة', 1),
('BUSINESS', N'Employer letter',                      N'خطاب من جهة العمل', 1),
('BUSINESS', N'Bank statement (last 3 months)',       N'كشف حساب بنكي لآخر 3 أشهر', 1),
('TRANSIT',  N'Onward flight ticket',                 N'تذكرة الرحلة التالية', 1),
('TRANSIT',  N'Visa of final destination',            N'تأشيرة الوجهة النهائية', 1),
('FAMILY',   N'Invitation letter from relative',      N'خطاب دعوة من قريب', 1),
('FAMILY',   N'Proof of family relationship',         N'إثبات صلة القرابة', 1),
('FAMILY',   N'Host residence proof',                 N'إثبات إقامة المضيف', 1),
('STUDENT',  N'University admission letter',          N'خطاب القبول الجامعي', 1),
('STUDENT',  N'Proof of tuition payment or funding',  N'إثبات سداد الرسوم أو التمويل', 1),
('STUDENT',  N'Academic transcripts',                 N'كشف الدرجات الأكاديمي', 1),
('WORK',     N'Employment contract',                  N'عقد العمل', 1),
('WORK',     N'Educational certificates',             N'الشهادات الدراسية', 1),
('WORK',     N'Police clearance certificate',         N'شهادة خلو من السوابق', 1),
('MEDICAL',  N'Medical report',                       N'تقرير طبي', 1),
('MEDICAL',  N'Hospital appointment letter',          N'خطاب موعد من المستشفى', 1),
('MEDICAL',  N'Proof of funds for treatment',         N'إثبات القدرة المالية للعلاج', 1),
('UMRAH',    N'Vaccination certificate',              N'شهادة التطعيمات', 1),
('UMRAH',    N'Accredited agency package confirmation', N'تأكيد باقة من وكالة معتمدة', 1),
('UMRAH',    N'Mahram proof (if applicable)',         N'إثبات المحرم (إن وجد)', 0),
('HAJJ',     N'Hajj registration confirmation',       N'تأكيد التسجيل للحج', 1),
('HAJJ',     N'Meningitis vaccination certificate',   N'شهادة تطعيم الالتهاب السحائي', 1),
('HAJJ',     N'Medical fitness certificate',          N'شهادة اللياقة الطبية', 1);

INSERT dbo.RequiredDocuments (VisaId, NameEn, NameAr, IsMandatory)
SELECT v.VisaId, d.NameEn, d.NameAr, d.IsMandatory
FROM dbo.Visas v
JOIN dbo.VisaTypes t ON t.VisaTypeId = v.VisaTypeId
JOIN #Docs d ON d.TypeCode = t.Code OR d.TypeCode = 'ALL';

/* ---------- 6. application centers (15) ---------- */
INSERT dbo.Centers (Code, CityId, NameEn, NameAr, Address, Latitude, Longitude, Phone)
SELECT v.Code, c.CityId, v.NameEn, v.NameAr, v.Address, c.Latitude + v.dLat, c.Longitude + v.dLon, v.Phone
FROM (VALUES
 ('CAI-DT', N'Cairo',      N'Cairo Downtown Center',       N'مركز وسط القاهرة',       N'Demo address, Downtown Cairo',     0.0000, 0.0000, '+20 2 5555 0101'),
 ('CAI-NR', N'Cairo',      N'Cairo Nasr City Center',      N'مركز مدينة نصر',         N'Demo address, Nasr City',          0.0250, 0.1100, '+20 2 5555 0102'),
 ('CAI-NC', N'Cairo',      N'New Cairo Center',            N'مركز القاهرة الجديدة',   N'Demo address, New Cairo',         -0.0300, 0.2300, '+20 2 5555 0103'),
 ('GIZ-DK', N'Giza',       N'Giza Dokki Center',           N'مركز الدقي - الجيزة',    N'Demo address, Dokki, Giza',        0.0100, 0.0050, '+20 2 5555 0104'),
 ('ALX-SM', N'Alexandria', N'Alexandria Smouha Center',    N'مركز سموحة - الإسكندرية', N'Demo address, Smouha, Alexandria', 0.0000, 0.0300, '+20 3 5555 0105'),
 ('ALX-DT', N'Alexandria', N'Alexandria Downtown Center',  N'مركز وسط الإسكندرية',    N'Demo address, Downtown Alexandria', 0.0100, -0.0400, '+20 3 5555 0106'),
 ('MAN-01', N'Mansoura',   N'Mansoura Center',             N'مركز المنصورة',          N'Demo address, Mansoura',           0.0000, 0.0000, '+20 50 555 0107'),
 ('ARI-01', N'Arish',      N'Arish Center',                N'مركز العريش',            N'Demo address, Arish',              0.0000, 0.0000, '+20 68 555 0108'),
 ('LXR-01', N'Luxor',      N'Luxor Center',                N'مركز الأقصر',            N'Demo address, Luxor',              0.0000, 0.0000, '+20 95 555 0109'),
 ('ASW-01', N'Aswan',      N'Aswan Center',                N'مركز أسوان',             N'Demo address, Aswan',              0.0000, 0.0000, '+20 97 555 0110'),
 ('HRG-01', N'Hurghada',   N'Hurghada Center',             N'مركز الغردقة',           N'Demo address, Hurghada',           0.0000, 0.0000, '+20 65 555 0111'),
 ('AST-01', N'Assiut',     N'Assiut Center',               N'مركز أسيوط',             N'Demo address, Assiut',             0.0000, 0.0000, '+20 88 555 0112'),
 ('DXB-01', N'Dubai',      N'Dubai Deira Center',          N'مركز ديرة - دبي',        N'Demo address, Deira, Dubai',       0.0000, 0.0000, '+971 4 555 0113'),
 ('RUH-01', N'Riyadh',     N'Riyadh Olaya Center',         N'مركز العليا - الرياض',   N'Demo address, Olaya, Riyadh',      0.0000, 0.0000, '+966 11 555 0114'),
 ('IST-01', N'Istanbul',   N'Istanbul Sisli Center',       N'مركز شيشلي - إسطنبول',   N'Demo address, Sisli, Istanbul',    0.0000, 0.0000, '+90 212 555 0115')
) AS v (Code, City, NameEn, NameAr, Address, dLat, dLon, Phone)
JOIN dbo.Cities c ON c.NameEn = v.City;

/* ---------- 7. the graph: travel minutes between centers (undirected) ---------- */
INSERT dbo.CenterConnections (FromCenterId, ToCenterId, TravelMinutes)
SELECT CASE WHEN a.CenterId < b.CenterId THEN a.CenterId ELSE b.CenterId END,
       CASE WHEN a.CenterId < b.CenterId THEN b.CenterId ELSE a.CenterId END,
       v.Minutes
FROM (VALUES
 ('CAI-DT','CAI-NR',25),  ('CAI-DT','CAI-NC',40),  ('CAI-DT','GIZ-DK',20),
 ('CAI-NR','CAI-NC',20),  ('CAI-NR','GIZ-DK',35),  ('CAI-NC','GIZ-DK',45),
 ('ALX-SM','ALX-DT',15),  ('GIZ-DK','ALX-SM',165), ('CAI-DT','ALX-DT',170),
 ('CAI-DT','MAN-01',120), ('ALX-DT','MAN-01',110),
 ('CAI-DT','ARI-01',330), ('MAN-01','ARI-01',270),
 ('CAI-DT','AST-01',270), ('AST-01','LXR-01',270), ('LXR-01','ASW-01',180),
 ('LXR-01','HRG-01',240), ('CAI-DT','HRG-01',330),
 ('CAI-DT','DXB-01',330), ('CAI-DT','RUH-01',230), ('CAI-DT','IST-01',210),
 ('DXB-01','RUH-01',150), ('RUH-01','IST-01',270), ('DXB-01','IST-01',300)
) AS v (A, B, Minutes)
JOIN dbo.Centers a ON a.Code = v.A
JOIN dbo.Centers b ON b.Code = v.B;

/* ---------- 8. which visa types each center serves ---------- */
INSERT dbo.CenterVisaServices (CenterId, VisaTypeId)
SELECT c.CenterId, t.VisaTypeId
FROM dbo.Centers c CROSS JOIN dbo.VisaTypes t
WHERE t.Code IN ('TOURIST','BUSINESS','TRANSIT','FAMILY')
   OR (t.Code IN ('STUDENT','WORK','MEDICAL') AND c.Code IN ('CAI-DT','CAI-NC','GIZ-DK','ALX-SM','DXB-01','RUH-01','IST-01'))
   OR (t.Code = 'UMRAH' AND c.Code IN ('CAI-DT','CAI-NR','GIZ-DK','ALX-SM','ALX-DT','MAN-01','ARI-01','LXR-01','ASW-01','HRG-01','AST-01','RUH-01'))
   OR (t.Code = 'HAJJ'  AND c.Code IN ('CAI-DT','CAI-NR','ALX-SM','MAN-01','LXR-01','AST-01'));

/* ---------- 9. slots: 14 days back to 60 days ahead, Sun-Thu, 3 per day ---------- */
;WITH Days AS (
  SELECT DATEADD(DAY, CAST(v.n AS INT) - 15, @today) AS D
  FROM (SELECT TOP (75) ROW_NUMBER() OVER (ORDER BY (SELECT NULL)) AS n
        FROM sys.all_objects a CROSS JOIN sys.all_objects b) v
), WorkDays AS (
  SELECT D FROM Days WHERE DATEDIFF(DAY, '19000107', D) % 7 NOT IN (5, 6)   -- skip Friday and Saturday
)
INSERT dbo.Slots (CenterId, VisaTypeId, SlotDate, SlotTime, Capacity)
SELECT cs.CenterId, cs.VisaTypeId, w.D, tm.T, 4 + (cs.CenterId % 3) * 2
FROM dbo.CenterVisaServices cs
CROSS JOIN WorkDays w
CROSS JOIN (VALUES (CAST('09:00' AS TIME(0))), (CAST('11:00' AS TIME(0))), (CAST('13:00' AS TIME(0)))) tm (T);

/* ---------- 10. status flow used to build booking history ---------- */
DROP TABLE IF EXISTS #Flow;
CREATE TABLE #Flow (FinalStatus VARCHAR(30) NOT NULL, StepNo INT NOT NULL, Status VARCHAR(30) NOT NULL);
INSERT #Flow VALUES
('Submitted',1,'Submitted'),
('PaymentPending',1,'Submitted'),
('PaymentPending',2,'PaymentPending'),
('Paid',1,'Submitted'),
('Paid',2,'PaymentPending'),
('Paid',3,'Paid'),
('DocumentsUnderReview',1,'Submitted'),
('DocumentsUnderReview',2,'PaymentPending'),
('DocumentsUnderReview',3,'Paid'),
('DocumentsUnderReview',4,'DocumentsUnderReview'),
('AdditionalDocumentsRequired',1,'Submitted'),
('AdditionalDocumentsRequired',2,'PaymentPending'),
('AdditionalDocumentsRequired',3,'Paid'),
('AdditionalDocumentsRequired',4,'DocumentsUnderReview'),
('AdditionalDocumentsRequired',5,'AdditionalDocumentsRequired'),
('AppointmentConfirmed',1,'Submitted'),
('AppointmentConfirmed',2,'PaymentPending'),
('AppointmentConfirmed',3,'Paid'),
('AppointmentConfirmed',4,'DocumentsUnderReview'),
('AppointmentConfirmed',5,'AppointmentConfirmed'),
('Approved',1,'Submitted'),
('Approved',2,'PaymentPending'),
('Approved',3,'Paid'),
('Approved',4,'DocumentsUnderReview'),
('Approved',5,'AppointmentConfirmed'),
('Approved',6,'Approved'),
('Rejected',1,'Submitted'),
('Rejected',2,'PaymentPending'),
('Rejected',3,'Paid'),
('Rejected',4,'DocumentsUnderReview'),
('Rejected',5,'AppointmentConfirmed'),
('Rejected',6,'Rejected'),
('Cancelled',1,'Submitted'),
('Cancelled',2,'PaymentPending'),
('Cancelled',3,'Cancelled');

/* ---------- 11. 50 demo bookings across all statuses ---------- */
DROP TABLE IF EXISTS #VisaRank;
SELECT ROW_NUMBER() OVER (ORDER BY VisaId) AS rk, VisaId, VisaTypeId, Fee INTO #VisaRank FROM dbo.Visas;

DROP TABLE IF EXISTS #SlotRank;
SELECT SlotId, VisaTypeId, SlotDate,
       CASE WHEN SlotDate < @today THEN 1 ELSE 0 END AS IsPast,
       ROW_NUMBER() OVER (PARTITION BY VisaTypeId, CASE WHEN SlotDate < @today THEN 1 ELSE 0 END ORDER BY SlotId) AS rk
INTO #SlotRank FROM dbo.Slots;

DROP TABLE IF EXISTS #DemoUsers;
SELECT ROW_NUMBER() OVER (ORDER BY UserId) AS rn, UserId INTO #DemoUsers FROM dbo.Users WHERE Role = 'User';

DECLARE @VisaCount INT = (SELECT COUNT(*) FROM #VisaRank);

;WITH N AS (
  SELECT TOP (50) CAST(ROW_NUMBER() OVER (ORDER BY (SELECT NULL)) AS INT) AS n FROM sys.all_objects
), B AS (
  SELECT n,
         CHOOSE((n % 9) + 1, 'Submitted','PaymentPending','Paid','DocumentsUnderReview','AdditionalDocumentsRequired',
                'AppointmentConfirmed','Approved','Rejected','Cancelled') AS Status,
         ((n * 7) % @VisaCount) + 1 AS vrk
  FROM N
), V AS (
  SELECT B.n, B.Status, vr.VisaId, vr.VisaTypeId, vr.Fee,
         CASE WHEN B.Status IN ('Approved','Rejected') THEN 1 ELSE 0 END AS WantPast
  FROM B JOIN #VisaRank vr ON vr.rk = B.vrk
), R AS (
  SELECT V.*, CAST(ROW_NUMBER() OVER (PARTITION BY V.VisaTypeId, V.WantPast ORDER BY V.n) AS INT) AS g FROM V
)
INSERT dbo.Bookings (ReferenceCode, UserId, VisaId, SlotId, Status, FeeAmount, TravelDate, CreatedAt, UpdatedAt)
SELECT 'VB-' + CAST(100000 + (R.n * 7919) % 900000 AS VARCHAR(10)),
       du.UserId, R.VisaId, sr.SlotId, R.Status, R.Fee,
       DATEADD(DAY, 30 + (R.n * 3) % 60, @today),
       ca.CreatedAt, ca.CreatedAt
FROM R
JOIN #DemoUsers du ON du.rn = (R.n % 3) + 1
JOIN #SlotRank sr ON sr.VisaTypeId = R.VisaTypeId AND sr.IsPast = R.WantPast AND sr.rk = R.g * 5
CROSS APPLY (SELECT CASE WHEN R.WantPast = 1
                         THEN CAST(DATEADD(DAY, -10, sr.SlotDate) AS DATETIME2)
                         ELSE DATEADD(HOUR, -(((R.n % 9) + 1) * 20), SYSUTCDATETIME()) END AS CreatedAt) ca;

DECLARE @BookingCount INT = (SELECT COUNT(*) FROM dbo.Bookings);
IF @BookingCount <> 50 THROW 50001, N'Seed error: expected 50 demo bookings', 1;

-- slots used by active (non-cancelled) bookings
UPDATE s SET BookedCount = x.cnt
FROM dbo.Slots s
JOIN (SELECT SlotId, COUNT(*) AS cnt FROM dbo.Bookings WHERE Status <> 'Cancelled' GROUP BY SlotId) x ON x.SlotId = s.SlotId;

-- simulate other applicants: the next 7 days of Tourist slots at the four Cairo/Giza centers are full,
-- so the nearest-appointment search has to look further away (nice demo of the shortest-path logic)
UPDATE s SET BookedCount = s.Capacity
FROM dbo.Slots s
JOIN dbo.Centers c ON c.CenterId = s.CenterId
JOIN dbo.VisaTypes t ON t.VisaTypeId = s.VisaTypeId
WHERE c.Code IN ('CAI-DT','CAI-NR','CAI-NC','GIZ-DK') AND t.Code = 'TOURIST'
  AND s.SlotDate BETWEEN @today AND DATEADD(DAY, 7, @today);

/* ---------- 12. applicants, payments, documents, history, notifications ---------- */
INSERT dbo.Applicants (BookingId, FullName, PassportNumber, Nationality, DateOfBirth, Gender, PassportExpiry, Phone, Email)
SELECT b.BookingId, u.FullName,
       'A' + RIGHT('00000000' + CAST(CAST(b.BookingId AS BIGINT) * 7331 % 100000000 AS VARCHAR(8)), 8),
       N'Egyptian', DATEADD(YEAR, -(24 + b.BookingId % 20), @today), u.Gender,
       DATEADD(YEAR, 2 + b.BookingId % 6, @today), u.Phone, u.Email
FROM dbo.Bookings b JOIN dbo.Users u ON u.UserId = b.UserId;

INSERT dbo.Payments (BookingId, Amount, Currency, Method, CardLast4, Status, ProviderRef, FailureReason, CreatedAt)
SELECT b.BookingId, b.FeeAmount, 'USD', 'SimulatedCard',
       RIGHT('0000' + CAST((b.BookingId * 37) % 10000 AS VARCHAR(4)), 4),
       CASE WHEN b.Status = 'PaymentPending' THEN 'Failed' ELSE 'Success' END,
       'SIM-' + RIGHT('000000' + CAST(b.BookingId AS VARCHAR(10)), 6),
       CASE WHEN b.Status = 'PaymentPending' THEN 'CARD_DECLINED' ELSE NULL END,
       DATEADD(HOUR, 2, b.CreatedAt)
FROM dbo.Bookings b
WHERE b.Status IN ('Paid','DocumentsUnderReview','AdditionalDocumentsRequired','AppointmentConfirmed','Approved','Rejected')
   OR (b.Status = 'PaymentPending' AND b.BookingId % 2 = 0);

INSERT dbo.UploadedDocuments (BookingId, RequiredDocId, FileName, StoredPath, ContentType, SizeBytes, Status, UploadedAt)
SELECT b.BookingId, rd.DocId,
       'doc_' + CAST(b.BookingId AS VARCHAR(10)) + '_' + CAST(rd.DocId AS VARCHAR(10)) + '.pdf',
       'uploads/demo/doc_' + CAST(b.BookingId AS VARCHAR(10)) + '_' + CAST(rd.DocId AS VARCHAR(10)) + '.pdf',
       'application/pdf', 150000 + rd.DocId * 13,
       CASE WHEN b.Status = 'AdditionalDocumentsRequired' THEN 'Rejected' ELSE 'Accepted' END,
       DATEADD(HOUR, 3, b.CreatedAt)
FROM dbo.Bookings b
CROSS APPLY (SELECT TOP (2) r.DocId FROM dbo.RequiredDocuments r WHERE r.VisaId = b.VisaId ORDER BY r.DocId) rd
WHERE b.Status IN ('DocumentsUnderReview','AdditionalDocumentsRequired','AppointmentConfirmed','Approved','Rejected');

DECLARE @AdminId INT = (SELECT UserId FROM dbo.Users WHERE Role = 'Admin');
INSERT dbo.StatusHistory (BookingId, OldStatus, NewStatus, Note, ChangedBy, ChangedAt)
SELECT b.BookingId,
       LAG(f.Status) OVER (PARTITION BY b.BookingId ORDER BY f.StepNo),
       f.Status,
       CASE WHEN f.Status = 'Rejected' THEN N'Financial documents did not meet the requirements'
            WHEN f.Status = 'AdditionalDocumentsRequired' THEN N'Please upload a clearer bank statement'
            WHEN f.Status = 'Approved' THEN N'Visa approved'
            ELSE NULL END,
       CASE WHEN f.StepNo >= 4 THEN @AdminId END,
       DATEADD(HOUR, f.StepNo * 6, b.CreatedAt)
FROM dbo.Bookings b
JOIN #Flow f ON f.FinalStatus = b.Status;

UPDATE b SET UpdatedAt = h.LastChange
FROM dbo.Bookings b
JOIN (SELECT BookingId, MAX(ChangedAt) AS LastChange FROM dbo.StatusHistory GROUP BY BookingId) h ON h.BookingId = b.BookingId;

INSERT dbo.Notifications (UserId, NotificationType, Title, Body, IsRead, BookingId, CreatedAt)
SELECT b.UserId, 'Status', N'status.' + b.Status,
       N'{"reference":"' + b.ReferenceCode + N'","status":"' + b.Status + N'"}',
       CASE WHEN b.BookingId % 2 = 0 THEN 1 ELSE 0 END, b.BookingId, b.UpdatedAt
FROM dbo.Bookings b;

INSERT dbo.AgentAvailability (AgentId, IsOnline, LastSeenAt)
SELECT UserId, CASE WHEN Email LIKE 'agent1@%' THEN 1 ELSE 0 END, SYSUTCDATETIME()
FROM dbo.Users WHERE Role = 'Agent';

/* ---------- done ---------- */
SELECT 'Seed finished' AS Result,
       (SELECT COUNT(*) FROM dbo.Visas) AS Visas,
       (SELECT COUNT(*) FROM dbo.Slots) AS Slots,
       (SELECT COUNT(*) FROM dbo.Bookings) AS Bookings;
GO
GO

/* ---------- demo support conversations: one waiting, one closed with a rating ---------- */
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
GO
