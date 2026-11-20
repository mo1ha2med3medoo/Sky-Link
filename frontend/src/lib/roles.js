// Where each kind of user lands after signing in: administrators go straight to the admin panel.
export const homeFor = (user) => (user && user.role === 'Admin' ? '/admin' : '/');
export const isAdmin = (user) => Boolean(user && user.role === 'Admin');
