//************************************************************************
//* LuxC4D - CINEMA 4D plug-in for export to LuxRender                   *
//* (http://www.luxrender.net)                                           *
//*                                                                      *
//* Author:                                                              *
//* Marcus Spranger (abstrax)                                            *
//*                                                                      *
//************************************************************************
//*                                                                      *
//* This file is part of LuxC4D.                                         *
//*                                                                      *
//* LuxC4D is free software: you can redistribute it and/or modify       *
//* it under the terms of the GNU General Public License as published by *
//* the Free Software Foundation, either version 3 of the License, or    *
//* (at your option) any later version.                                  *
//*                                                                      *
//* LuxC4D is distributed in the hope that it will be useful,            *
//* but WITHOUT ANY WARRANTY; without even the implied warranty of       *
//* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the        *
//* GNU General Public License for more details.                         *
//*                                                                      *
//* You should have received a copy of the GNU General Public License    *
//* along with LuxC4D.  If not, see <http://www.gnu.org/licenses/>.      *
//************************************************************************

// LuxC4D sampling-group resource adapted for Cinecycles. See PROVENANCE.md.
CONTAINER vpcinecycles
{
	NAME vpcinecycles;
	INCLUDE VPbase;
	GROUP ID_VIDEOPOSTPROPERTIES
	{
		GROUP CC_GROUP_SAMPLING
		{
			DEFAULT 1;
			STATICTEXT CC_STATUS { ANIM OFF; }
			LONG CC_FINAL_SAMPLES { ANIM OFF; MIN 1; MAX 1048576; }
			LONG CC_PREVIEW_SAMPLES { ANIM OFF; MIN 1; MAX 1048576; }
			LONG CC_PREVIEW_SCALE { ANIM OFF; MIN 1; MAX 100; }
			LONG CC_MAX_BOUNCES { ANIM OFF; MIN 0; MAX 1024; }
		}
	}
}

