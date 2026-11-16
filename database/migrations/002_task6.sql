/* Task 6 migration: use this INSTEAD of reset-demo.ps1 if you want to keep the data you already have.
   - adds Payments.FailureReason
   - converts the old demo notifications ("Application update") to the new event-key format
   Safe to run more than once. Run it in SSMS (or: Invoke-Sqlcmd -InputFile ...). */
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
