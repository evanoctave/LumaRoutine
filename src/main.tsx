import React from "react";
import ReactDOM from "react-dom/client";
import { RouterProvider, createBrowserRouter } from "react-router-dom";
import App from "./App";
import Home from "./pages/Home";
import Results from "./pages/Results";
import Report from "./pages/Report";
import Saved from "./pages/Saved";
import Exposure from "./pages/Exposure";
import About from "./pages/About";
import NotFound from "./pages/NotFound";
import "./styles.css";

const router = createBrowserRouter([
  {
    path: "/",
    element: <App />,
    children: [
      { index: true, element: <Home /> },
      { path: "results", element: <Results /> },
      { path: "report/:id", element: <Report /> },
      { path: "saved", element: <Saved /> },
      { path: "exposure", element: <Exposure /> },
      { path: "about", element: <About /> },
      { path: "*", element: <NotFound /> },
    ],
  },
]);

ReactDOM.createRoot(document.getElementById("root")!).render(
  <React.StrictMode>
    <RouterProvider router={router} />
  </React.StrictMode>,
);
