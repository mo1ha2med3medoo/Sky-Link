# ER diagram

```mermaid
erDiagram
  Cities ||--o{ Users : "lives in"
  Cities ||--o{ Centers : "hosts"
  Countries ||--o{ Visas : "offers"
  VisaTypes ||--o{ Visas : "classifies"
  Visas ||--o{ RequiredDocuments : "requires"
  Centers ||--o{ CenterConnections : "from"
  Centers ||--o{ CenterConnections : "to"
  Centers ||--o{ CenterVisaServices : "serves"
  VisaTypes ||--o{ CenterVisaServices : "served at"
  Centers ||--o{ Slots : "has"
  VisaTypes ||--o{ Slots : "for"
  Users ||--o{ Bookings : "makes"
  Visas ||--o{ Bookings : "for"
  Slots ||--o{ Bookings : "reserved by"
  Bookings ||--o{ Applicants : "has"
  Bookings ||--o{ UploadedDocuments : "has"
  RequiredDocuments ||--o{ UploadedDocuments : "satisfies"
  Bookings ||--o{ Payments : "paid by"
  Bookings ||--o{ StatusHistory : "tracked by"
  Users ||--o{ StatusHistory : "changed by"
  Users ||--o{ Notifications : "receives"
  Bookings ||--o{ Notifications : "about"
  Users ||--o{ ChatSessions : "opens"
  ChatSessions ||--o{ ChatMessages : "contains"
  ChatSessions ||--o{ SupportTickets : "escalates to"
  Users ||--o{ SupportTickets : "requests"
  Users ||--o{ SupportTickets : "assigned to agent"
  Bookings ||--o{ SupportTickets : "concerns"
  Users ||--o| AgentAvailability : "agent status"
  Users ||--o{ AuditLog : "performs"

  Users { int UserId PK  string Email UK  string Role  int CityId FK }
  Cities { int CityId PK  string NameEn UK  string CountryCode }
  Countries { int CountryId PK  string Code UK }
  VisaTypes { int VisaTypeId PK  string Code UK }
  Visas { int VisaId PK  int CountryId FK  int VisaTypeId FK  decimal Fee  int ProcessingDays }
  RequiredDocuments { int DocId PK  int VisaId FK  bit IsMandatory }
  Centers { int CenterId PK  string Code UK  int CityId FK }
  CenterConnections { int ConnectionId PK  int FromCenterId FK  int ToCenterId FK  int TravelMinutes }
  CenterVisaServices { int CenterId PK  int VisaTypeId PK }
  Slots { int SlotId PK  int CenterId FK  int VisaTypeId FK  date SlotDate  int Capacity  int BookedCount }
  Bookings { int BookingId PK  string ReferenceCode UK  int UserId FK  int VisaId FK  int SlotId FK  string Status }
  Applicants { int ApplicantId PK  int BookingId FK  string PassportNumber }
  UploadedDocuments { int DocumentId PK  int BookingId FK  int RequiredDocId FK  string Status }
  Payments { int PaymentId PK  int BookingId FK  decimal Amount  string CardLast4  string Status }
  StatusHistory { int HistoryId PK  int BookingId FK  string NewStatus  int ChangedBy FK }
  Notifications { int NotificationId PK  int UserId FK  bit IsRead }
  ChatSessions { int SessionId PK  int UserId FK  string Status }
  ChatMessages { bigint MessageId PK  int SessionId FK  string Sender  string Provider }
  SupportTickets { int TicketId PK  int UserId FK  int AssignedAgentId FK  string Status  int Priority }
  AgentAvailability { int AgentId PK  bit IsOnline }
  AuditLog { bigint AuditId PK  int UserId FK  string ActionType }
  EmailOutbox { int EmailId PK  string ToEmail  string Status }
```

## Notes
- Each undirected graph edge is stored once in `CenterConnections` (`FromCenterId < ToCenterId`); the API loads both directions into memory for Dijkstra.
- Double booking is prevented in the API with a transaction that locks the slot row; the `CK_Slots_Booked` constraint is the last line of defense (`BookedCount <= Capacity`).
- `Payments.CardLast4` is the only card data stored (simulated payments).
