**It’s a manageable amount to learn.** Your `web/src` has **26 application files**, including **nine page components**. Several files are small reusable controls. Most of the behavior follows the same pattern—collect input, call the API, and display the result.

For presentation preparation, I would concentrate on explaining:

- How React builds the screens and holds changing values in state.
- How a URL opens the correct page.
- How login and session handling work.
- How the website sends requests to Express.
- How staff and technician controls differ.
- How the screen updates after a successful save or an error.

Your current implementation uses **`sessionStorage` to preserve login across page reloads**. Earlier notes describing a reload signing you out refer to the older implementation.

The following is the complete file breakdown. The descriptions explain each file’s responsibility, without implying that every file was created manually from scratch.

**These files start the website and connect its main parts.**

| File | Functionality it serves |
|---|---|
| [index.html](C:/COP4331/mern-app/web/index.html) | Supplies the HTML page containing the `root` element where React mounts. Also sets basic page information and the mobile viewport. |
| [src/main.tsx](C:/COP4331/mern-app/web/src/main.tsx) | Starts React, loads the stylesheet, and wraps `App` in `BrowserRouter`. This enables navigation using browser URLs. |
| [src/App.tsx](C:/COP4331/mern-app/web/src/App.tsx) | Maps URLs to pages. Wraps the application in `AuthProvider` and puts signed-in pages behind `ProtectedRoute`. Staff pages also go through `StaffRoute`. |
| [src/api.ts](C:/COP4331/mern-app/web/src/api.ts) | Sends HTTP requests using `fetch`. Adds JSON bodies and authorization headers, reads responses, handles empty responses, and converts failures into readable errors. It also defines the account/session data types. |
| [src/auth/AuthProvider.tsx](C:/COP4331/mern-app/web/src/auth/AuthProvider.tsx) | Manages the current user, login, logout, session storage, and token refresh. Its `authedRequest` attaches the access token and can refresh once and retry when the API returns `401`. |
| [src/auth/useAuth.ts](C:/COP4331/mern-app/web/src/auth/useAuth.ts) | Exposes the shared authentication context to components. A page calls `useAuth()` to obtain the current user, logout function, or authenticated request function. |
| [src/hooks/useApiData.ts](C:/COP4331/mern-app/web/src/hooks/useApiData.ts) | Reuses the same loading logic across pages. Requests data when a path changes, tracks loading/errors/results, and provides `reload()` and `setData()`. It ignores results from obsolete requests. |
| [src/workOrders/types.ts](C:/COP4331/mern-app/web/src/workOrders/types.ts) | Defines the expected work order, checklist, technician, and status shapes. Supplies readable labels, date/name formatting, staff checks, final-status checks, and technician dropdown labels. |

For these files, understand this sequence:

```text
Page button → event handler → authedRequest → apiRequest → Express
           ← screen state  ← returned JSON ← saved result
```

**The nine pages provide the features someone actually uses.**

All of these are inside `web/src/pages/`.

| File | Functionality it serves |
|---|---|
| [LoginPage.tsx](C:/COP4331/mern-app/web/src/pages/LoginPage.tsx) | Collects username/email and password, calls the shared login function, displays errors, and opens the requested page after login. An unverified account gets verification instructions and a resend option. |
| [RegisterPage.tsx](C:/COP4331/mern-app/web/src/pages/RegisterPage.tsx) | Collects account details and posts registration to the API. After success, displays the check-your-email instructions and resend form. |
| [ForgotPasswordPage.tsx](C:/COP4331/mern-app/web/src/pages/ForgotPasswordPage.tsx) | Sends the entered email to the password-reset endpoint and displays the server’s response. |
| [ResetPasswordPage.tsx](C:/COP4331/mern-app/web/src/pages/ResetPasswordPage.tsx) | Reads the reset token from the URL, checks that the new passwords match, and sends the token and password to Express. |
| [WelcomePage.tsx](C:/COP4331/mern-app/web/src/pages/WelcomePage.tsx) | Implements the **Account** page despite its filename. Calls `/api/auth/me` and displays the returned name, username, email, and role. |
| [WorkOrderListPage.tsx](C:/COP4331/mern-app/web/src/pages/WorkOrderListPage.tsx) | Displays the job queue. Holds search/status/priority filters, builds the API query, and renders loading, error, empty, or results states. Staff see the creation control. The API returns a technician’s assigned jobs. |
| [WorkOrderFormPage.tsx](C:/COP4331/mern-app/web/src/pages/WorkOrderFormPage.tsx) | Handles both **create and edit**. Stores form values, manages checklist task inputs, removes blank tasks, and sends either `POST` or `PATCH`. After success, navigates to the job’s detail page. |
| [WorkOrderDetailPage.tsx](C:/COP4331/mern-app/web/src/pages/WorkOrderDetailPage.tsx) | Displays one job, checklist progress, assignment, and available actions. Handles starting/completing work, checking tasks, cancellation, and deletion. Uses confirmation prompts and displays the updated work order returned by the API. |
| [UsersPage.tsx](C:/COP4331/mern-app/web/src/pages/UsersPage.tsx) | Gives staff a list of accounts and controls for switching another account between technician and dispatcher. Requests confirmation, sends the role change, and updates the displayed row. Admin accounts and the current user have no role-change control. |

For the work order list, one detail worth knowing is **`draft` versus `applied` filters**. Typing changes the draft values. Clicking **Apply filters** changes the values used in the API request.

**The components provide reusable controls and page structure.**

All of these are inside `web/src/components/`.

| File | Functionality it serves |
|---|---|
| [Layout.tsx](C:/COP4331/mern-app/web/src/components/Layout.tsx) | Builds the common header, navigation, user information, and logout button. Shows the Users navigation item for staff. Its `Outlet` displays the currently selected page. |
| [ProtectedRoute.tsx](C:/COP4331/mern-app/web/src/components/ProtectedRoute.tsx) | Sends guests to login before opening protected pages. Remembers a requested page, while intentional logout prevents the next person being redirected to the previous user’s page. |
| [StaffRoute.tsx](C:/COP4331/mern-app/web/src/components/StaffRoute.tsx) | Restricts the create, edit, and users pages to admins and dispatchers. Express separately enforces permissions on API calls. |
| [Field.tsx](C:/COP4331/mern-app/web/src/components/Field.tsx) | Reuses labeled text inputs and optional hints. Password fields get a show/hide button. Connects labels and hints to inputs for accessibility. |
| [SelectField.tsx](C:/COP4331/mern-app/web/src/components/SelectField.tsx) | Reuses labeled dropdowns. Turns supplied values and labels into options and supports an empty selection. |
| [StatusBadge.tsx](C:/COP4331/mern-app/web/src/components/StatusBadge.tsx) | Displays a readable, consistently styled job status such as Assigned or In Progress. |
| [PriorityBadge.tsx](C:/COP4331/mern-app/web/src/components/PriorityBadge.tsx) | Displays the job’s priority using shared labels and styling. |
| [ResendVerification.tsx](C:/COP4331/mern-app/web/src/components/ResendVerification.tsx) | Collects an email address, requests another verification email, and displays progress, success messages, or errors. |
| [AssignForm.tsx](C:/COP4331/mern-app/web/src/components/AssignForm.tsx) | Loads available technicians and displays their active job counts. Labels the first API-sorted choice Recommended, submits the selected ID through the parent callback, and reloads counts after assignment. |

**The website’s appearance is concentrated in one file.**

[**src/index.css**](C:/COP4331/mern-app/web/src/index.css) defines the colors, typography, spacing, forms, tables, cards, badges, focus styles, and responsive layouts. Its media queries adapt the desktop layout for smaller screens.

Be prepared to explain one responsive example, such as how the work order table adapts to a narrow screen, and one accessibility example, such as visible labels or keyboard focus styling.

**The remaining files support building, configuration, and testing.**

You should know their purpose well enough to locate them when asked.

| File | Purpose |
|---|---|
| [package.json](C:/COP4331/mern-app/web/package.json) | Lists libraries and commands. React builds the UI, React Router handles navigation, Vite runs/builds the site, and Vitest runs tests. |
| [package-lock.json](C:/COP4331/mern-app/web/package-lock.json) | Generated record of resolved dependency versions, used by `npm ci` for reproducible installation. |
| [vite.config.ts](C:/COP4331/mern-app/web/vite.config.ts) | Enables the React plugin and configures Vitest’s simulated browser environment and test setup file. |
| [tsconfig.json](C:/COP4331/mern-app/web/tsconfig.json) | Connects the application and tooling TypeScript configurations. |
| [tsconfig.app.json](C:/COP4331/mern-app/web/tsconfig.app.json) | Configures TypeScript checking for application source files and JSX. |
| [tsconfig.node.json](C:/COP4331/mern-app/web/tsconfig.node.json) | Configures TypeScript checking for the Vite configuration. |
| [.oxlintrc.json](C:/COP4331/mern-app/web/.oxlintrc.json) | Configures lint checks, including rules about React hooks and component exports. |
| [.gitignore](C:/COP4331/mern-app/web/.gitignore) | Excludes dependencies, build output, logs, and selected local editor files from Git. |
| [.env.example](C:/COP4331/mern-app/web/.env.example) | Documents `VITE_API_BASE_URL`, which tells the browser build where its API is. |
| [src/api.test.ts](C:/COP4331/mern-app/web/src/api.test.ts) | Tests the HTTP wrapper’s requests, responses, and error handling. |
| [src/App.test.tsx](C:/COP4331/mern-app/web/src/App.test.tsx) | Tests account screens and authentication-related UI flows. |
| [src/auth/AuthProvider.test.tsx](C:/COP4331/mern-app/web/src/auth/AuthProvider.test.tsx) | Tests session behavior, including persistence and token refresh. |
| [src/WorkOrders.test.tsx](C:/COP4331/mern-app/web/src/WorkOrders.test.tsx) | Tests job screens, filters, assignment, checklist actions, role controls, and related behavior. |
| [src/test/helpers.ts](C:/COP4331/mern-app/web/src/test/helpers.ts) | Supplies fake users, jobs, and API responses for tests. |
| [src/test/setup.ts](C:/COP4331/mern-app/web/src/test/setup.ts) | Loads test assertions and cleans up rendered components and mocks after each test. |

**For your actual presentation, practice one connected walkthrough.**

1. **Sign in.** Explain how the login page calls `AuthProvider`, which obtains and stores the session.
2. **Find or create a job.** Explain form state and the API request.
3. **Assign a technician.** Explain that Express calculates workload counts and the website displays the recommendation.
4. **Check a task.** Explain that the detail page sends a checklist update and renders the returned job.
5. **Discuss permissions.** Explain how the website chooses which controls to show and how Express enforces access.
6. **Show user management.** Explain the confirmation, role-change request, and row update.

I would study **`App.tsx`, `AuthProvider.tsx`, `api.ts`, the three work order pages, `AssignForm.tsx`, and `UsersPage.tsx`** most closely. If you can trace those actions through those files, you’ll understand the main web implementation.