USE VisaBooking;
GO
IF COL_LENGTH('dbo.Payments', 'FailureReason') IS NULL
  ALTER TABLE dbo.Payments ADD FailureReason VARCHAR(40) NULL;
GO
UPDATE dbo.Payments SET FailureReason = 'CARD_DECLINED' WHERE Status = 'Failed' AND FailureReason IS NULL;

UPDATE n SET NotificationType = 'Status',
             Title = N'status.' + b.Status,
             Body = N'{"reference":"' + b.ReferenceCode + N'","status":"' + b.Status + N'"}'
FROM dbo.Notifications n JOIN dbo.Bookings b ON b.BookingId = n.BookingId
WHERE n.Title = N'Application update';
GO
