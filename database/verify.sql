USE VisaBooking;
GO
-- 1) Row count per table
SELECT 'Cities' AS TableName, COUNT(*) AS Rows FROM dbo.Cities UNION ALL
SELECT 'Users', COUNT(*) FROM dbo.Users UNION ALL
SELECT 'Countries', COUNT(*) FROM dbo.Countries UNION ALL
SELECT 'VisaTypes', COUNT(*) FROM dbo.VisaTypes UNION ALL
SELECT 'Visas', COUNT(*) FROM dbo.Visas UNION ALL
SELECT 'RequiredDocuments', COUNT(*) FROM dbo.RequiredDocuments UNION ALL
SELECT 'Centers', COUNT(*) FROM dbo.Centers UNION ALL
SELECT 'CenterConnections', COUNT(*) FROM dbo.CenterConnections UNION ALL
SELECT 'CenterVisaServices', COUNT(*) FROM dbo.CenterVisaServices UNION ALL
SELECT 'Slots', COUNT(*) FROM dbo.Slots UNION ALL
SELECT 'Bookings', COUNT(*) FROM dbo.Bookings UNION ALL
SELECT 'Applicants', COUNT(*) FROM dbo.Applicants UNION ALL
SELECT 'UploadedDocuments', COUNT(*) FROM dbo.UploadedDocuments UNION ALL
SELECT 'Payments', COUNT(*) FROM dbo.Payments UNION ALL
SELECT 'StatusHistory', COUNT(*) FROM dbo.StatusHistory UNION ALL
SELECT 'Notifications', COUNT(*) FROM dbo.Notifications UNION ALL
SELECT 'AgentAvailability', COUNT(*) FROM dbo.AgentAvailability;

-- 2) Bookings per status (all 9 statuses should appear)
SELECT Status, COUNT(*) AS Bookings FROM dbo.Bookings GROUP BY Status ORDER BY Bookings DESC, Status;

-- 3) Join across bookings / visas / slots / centers
SELECT TOP (10) b.ReferenceCode, b.Status, co.NameEn AS Country, vt.NameEn AS VisaType,
       c.NameEn AS Center, s.SlotDate, s.SlotTime, u.FullName
FROM dbo.Bookings b
JOIN dbo.Visas v ON v.VisaId = b.VisaId
JOIN dbo.Countries co ON co.CountryId = v.CountryId
JOIN dbo.VisaTypes vt ON vt.VisaTypeId = v.VisaTypeId
JOIN dbo.Slots s ON s.SlotId = b.SlotId
JOIN dbo.Centers c ON c.CenterId = s.CenterId
JOIN dbo.Users u ON u.UserId = b.UserId
ORDER BY b.BookingId;

-- 4) Integrity checks (every number should be 0)
SELECT
  (SELECT COUNT(*) FROM dbo.Slots WHERE BookedCount > Capacity) AS SlotsOverCapacity,
  (SELECT COUNT(*) FROM dbo.Bookings b JOIN dbo.Visas v ON v.VisaId = b.VisaId
     JOIN dbo.Slots s ON s.SlotId = b.SlotId WHERE s.VisaTypeId <> v.VisaTypeId) AS BookingSlotTypeMismatch,
  (SELECT COUNT(*) FROM dbo.Bookings b WHERE NOT EXISTS
     (SELECT 1 FROM dbo.StatusHistory h WHERE h.BookingId = b.BookingId AND h.NewStatus = b.Status)) AS BookingsWithoutMatchingHistory;

-- 5) The centers graph (24 undirected edges, connected)
SELECT a.Code AS FromCenter, b.Code AS ToCenter, e.TravelMinutes
FROM dbo.CenterConnections e
JOIN dbo.Centers a ON a.CenterId = e.FromCenterId
JOIN dbo.Centers b ON b.CenterId = e.ToCenterId
ORDER BY e.TravelMinutes;

-- 6) Preview of "earliest free Tourist slot per center" (what Task 4 will do with Dijkstra)
SELECT c.Code, c.NameEn, MIN(CAST(s.SlotDate AS DATETIME) + CAST(s.SlotTime AS DATETIME)) AS EarliestFreeSlot
FROM dbo.Slots s
JOIN dbo.Centers c ON c.CenterId = s.CenterId
JOIN dbo.VisaTypes t ON t.VisaTypeId = s.VisaTypeId
WHERE t.Code = 'TOURIST' AND s.SlotDate >= CAST(SYSDATETIME() AS DATE) AND s.BookedCount < s.Capacity
GROUP BY c.Code, c.NameEn
ORDER BY EarliestFreeSlot;
GO

-- 7) Support: the demo has one waiting and one closed conversation
SELECT Status, COUNT(*) AS Conversations FROM dbo.ChatSessions GROUP BY Status;
GO
